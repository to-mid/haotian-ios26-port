/** @file
  Dual-sink SerialPortLib for haotian: framebuffer + USB CDC-ACM.

  Why a library and not a driver
  ------------------------------
  The obvious approach -- a DXE driver that polls EFI_USB_DEVICE_PROTOCOL -- cannot work for
  the part of the log that matters most: SEC and PEI run long before DXE, so anything printed
  before the driver loads is lost.  This port already lost two debugging rounds that way
  (black screen, then a dead SEC) because the only sink was a panel nobody could read fast
  enough.

  SerialPortLib, by contrast, is linked into every module from SEC onward.  Replacing it with
  a wrapper means every DEBUG() call lands in both sinks with no edits anywhere else in the
  tree:

    - FrameBufferSerialPortLib  keeps rendering to the panel, unchanged behaviour.
    - this library tees the same bytes into a ring buffer, and a DXE driver
      (haotianPkg/Drivers/UsbCdcAcmDxe) drains that ring over a CDC-ACM gadget.

  Before DXE the USB side simply has nowhere to go, so output accumulates in the ring and is
  flushed the moment the gadget enumerates.  That is the whole point: the early SEC/PEI log --
  the part that explains a boot failure -- survives until a host attaches.

  Wiring
  ------
  SiliciumPkg.dsc.inc selects SerialPortLib by TARGET:

      !if $(TARGET) == DEBUG
        SerialPortLib|SiliciumPkg/Library/FrameBufferSerialPortLib/FrameBufferSerialPortLib.inf
      !else
        SerialPortLib|MdePkg/Library/BaseSerialPortLibNull/BaseSerialPortLibNull.inf
      !endif

  haotian.dsc overrides that with:

      !if $(TARGET) == DEBUG
        SerialPortLib|haotianPkg/Library/DualSerialPortLib/DualSerialPortLib.inf
      !endif

  RELEASE is deliberately left on the Null library: a shipping image should not carry a debug
  gadget, and a Null sink is what keeps RELEASE quiet.

  Both sinks are best-effort.  A logger must never be able to hang the code it instruments, so
  overflow drops the oldest bytes and every failure path returns success.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/SerialPortLib.h>

#include "DualSerialPortLib.h"
#include "FrameBufferSink.h"

//
// Payload capacity, i.e. the region minus the page-aligned header at its front.
//
#define LOG_RING_SIZE  (HAOTIAN_LOG_RING_SIZE - HAOTIAN_LOG_RING_HEADER_SIZE)

/**
  Locate the ring header and payload.

  The address is fixed and comes from the memory map, so no allocation and no library global is
  involved -- see DualSerialPortLib.h for why neither of those would work here.

  @return The ring header, never NULL.
**/
STATIC
HAOTIAN_LOG_RING_HEADER *
RingHeader (
  VOID
  )
{
  return (HAOTIAN_LOG_RING_HEADER *)(UINTN)HAOTIAN_LOG_RING_BASE;
}

STATIC
UINT8 *
RingPayload (
  VOID
  )
{
  return (UINT8 *)(UINTN)(HAOTIAN_LOG_RING_BASE + HAOTIAN_LOG_RING_HEADER_SIZE);
}

/**
  Append bytes to the ring buffer.

  When full, the oldest bytes are dropped and counted.  Keeping the newest output is far more
  useful than keeping the banner, and blocking here would deadlock the caller.

  @param[in] Data    Bytes to append.
  @param[in] Length  Number of bytes.
**/
STATIC
VOID
RingAppend (
  IN CONST UINT8  *Data,
  IN UINTN         Length
  )
{
  HAOTIAN_LOG_RING_HEADER  *Ring;
  UINT8                    *Payload;
  UINTN                     Space;
  UINTN                     First;

  Ring = RingHeader ();

  //
  // Refuse to touch the region until it carries our magic.  This is what makes a stale or
  // foreign region harmless: without this check a warm reboot could leave indices pointing
  // outside the payload, and the CopyMem below would scribble over whatever is there now.
  //
  if (Ring->Magic != HAOTIAN_LOG_RING_MAGIC || Ring->Size != LOG_RING_SIZE || Length == 0) {
    return;
  }

  Payload = RingPayload ();

  if (Length > LOG_RING_SIZE) {
    Data   += Length - LOG_RING_SIZE;
    Length  = LOG_RING_SIZE;
  }

  Space = LOG_RING_SIZE - Ring->Fill;
  if (Length > Space) {
    Ring->Dropped += Length - Space;
    Ring->Tail     = (Ring->Tail + (Length - Space)) % LOG_RING_SIZE;
    Ring->Fill     = LOG_RING_SIZE;
  } else {
    Ring->Fill += Length;
  }

  First = Length;
  if (Ring->Head + Length > LOG_RING_SIZE) {
    First = LOG_RING_SIZE - Ring->Head;
  }

  CopyMem (Payload + Ring->Head, Data, First);
  if (Length > First) {
    CopyMem (Payload, Data + First, Length - First);
  }

  Ring->Head = (Ring->Head + Length) % LOG_RING_SIZE;
}

/**
  Initialise the ring buffer.

  Called from SerialPortInitialize(), which SEC calls before the first DEBUG().  There is
  deliberately no allocation here: the region is a fixed physical address from the memory map,
  so it is usable from SEC where no heap exists.

  Initialisation is lazy and idempotent.  SEC, PEI and every DXE module each call this, and the
  first one wins -- later calls see the magic already set and leave the indices alone, which is
  what preserves any log already buffered.

  @retval EFI_SUCCESS  Always.  A failure here must not stop the boot.
**/
STATIC
EFI_STATUS
RingInitialize (
  VOID
  )
{
  HAOTIAN_LOG_RING_HEADER  *Ring;

  Ring = RingHeader ();

  if (Ring->Magic == HAOTIAN_LOG_RING_MAGIC && Ring->Size == LOG_RING_SIZE) {
    return EFI_SUCCESS;
  }

  ZeroMem (Ring, HAOTIAN_LOG_RING_HEADER_SIZE);

  Ring->Size    = LOG_RING_SIZE;
  Ring->Head    = 0;
  Ring->Tail    = 0;
  Ring->Fill    = 0;
  Ring->Dropped = 0;

  //
  // Magic last: it is the publish barrier.  RingAppend and the driver both key off it, so
  // setting it after the indices means no reader can observe a half-built header.
  //
  MemoryFence ();
  Ring->Magic = HAOTIAN_LOG_RING_MAGIC;

  return EFI_SUCCESS;
}

/**
  Initialize the serial device.

  Brings up the framebuffer sink and the ring that backs the USB sink.  The USB gadget itself
  is started later by UsbCdcAcmDxe; until then output simply accumulates.

  @retval EFI_SUCCESS  The framebuffer sink is ready.
**/
RETURN_STATUS
EFIAPI
SerialPortInitialize (
  VOID
  )
{
  RETURN_STATUS  Status;

  RingInitialize ();

  //
  // The framebuffer sink is what makes the panel readable; keep it exactly as upstream had it.
  //
  Status = FrameBufferSerialPortInitialize ();
  if (RETURN_ERROR (Status)) {
    //
    // No panel is not fatal: the USB sink can still carry the log.
    //
    DEBUG ((DEBUG_WARN, "DualSerialPortLib: framebuffer sink unavailable (%r), USB sink only\n", Status));
  }

  return Status;
}

/**
  Write data to both sinks.

  @param[in] Buffer         Bytes to write.
  @param[in] NumberOfBytes  Number of bytes.

  @return Number of bytes consumed by the framebuffer sink.
**/
UINTN
EFIAPI
SerialPortWrite (
  IN UINT8  *Buffer,
  IN UINTN   NumberOfBytes
  )
{
  UINTN  Written;

  if (Buffer == NULL || NumberOfBytes == 0) {
    return 0;
  }

  //
  // Tee into the ring first so the bytes survive even if the panel write is slow or the
  // framebuffer is not mapped yet.
  //
  RingAppend (Buffer, NumberOfBytes);

  Written = FrameBufferSerialPortWrite (Buffer, NumberOfBytes);

  //
  // Report full success to the caller: DebugLib treats a short write as an error and would
  // start dropping messages, which is worse than a sink that silently lags.
  //
  return (Written == 0) ? NumberOfBytes : Written;
}

/**
  Read data from the serial device.

  Not supported: the log is a one-way stream, and pretending otherwise would make a host
  terminal wait for input that never comes.

  @param[out] Buffer         Unused.
  @param[in]  NumberOfBytes  Unused.

  @return Always 0.
**/
UINTN
EFIAPI
SerialPortRead (
  OUT UINT8  *Buffer,
  IN  UINTN   NumberOfBytes
  )
{
  return 0;
}

/**
  Poll for unread data.

  @return Always FALSE: nothing is ever queued for the host to send us.
**/
BOOLEAN
EFIAPI
SerialPortPoll (
  VOID
  )
{
  return FALSE;
}

/**
  Set the serial device control bits.

  @param[in] Control  Unused.

  @retval EFI_UNSUPPORTED  The virtual port has no modem lines.
**/
RETURN_STATUS
EFIAPI
SerialPortSetControl (
  IN UINT32  Control
  )
{
  return EFI_UNSUPPORTED;
}

/**
  Get the serial device control bits.

  @param[out] Control  Unused.

  @retval EFI_UNSUPPORTED  The virtual port has no modem lines.
**/
RETURN_STATUS
EFIAPI
SerialPortGetControl (
  OUT UINT32  *Control
  )
{
  return EFI_UNSUPPORTED;
}

/**
  Set the serial device attributes.

  @param[in,out] BaudRate         Unused.
  @param[in,out] ReceiveFifoDepth Unused.
  @param[in,out] Timeout          Unused.
  @param[in,out] Parity           Unused.
  @param[in,out] DataBits         Unused.
  @param[in,out] StopBits         Unused.

  @retval EFI_UNSUPPORTED  A virtual port has no real line coding.
**/
RETURN_STATUS
EFIAPI
SerialPortSetAttributes (
  IN OUT UINT64              *BaudRate,
  IN OUT UINT32              *ReceiveFifoDepth,
  IN OUT UINT32              *Timeout,
  IN OUT EFI_PARITY_TYPE     *Parity,
  IN OUT UINT8               *DataBits,
  IN OUT EFI_STOP_BITS_TYPE  *StopBits
  )
{
  return EFI_UNSUPPORTED;
}
