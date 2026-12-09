/** @file
  USB CDC-ACM debug log sink for haotian.

  Why this exists
  ---------------
  haotian has no ESP partition (LUN0 ends at sda34, uefi-dada's UefiTraceDxe wants sda35), so
  UEFI-side on-disk diagnostics cannot be written.  The framebuffer logger does work, but it
  needs a human to read the panel: text scrolls away, nothing is machine-readable, and
  anything printed before the framebuffer is mapped is lost for good.

  This driver exposes a CDC-ACM serial gadget on the DWC3 controller so the whole log stream
  lands in a terminal on the host over the same USB cable already used for fastboot.

  It does not produce the log.  DualSerialPortLib (haotianPkg/Library/DualSerialPortLib) is the
  SerialPortLib every module links against; it tees every DEBUG() byte into a shared ring that
  starts filling in SEC.  This driver drains that ring once the host enumerates the gadget.
  Keeping the producer in a library is deliberate: a driver cannot capture SEC/PEI output, and
  those are exactly the lines that explain a boot failure.

  Endpoint indices
  ----------------
  EFI_USB_DEVICE_PROTOCOL addresses endpoints by the order they appear in the endpoint
  descriptor table handed to Start(), NOT by hardware endpoint number.  This driver publishes
  exactly three endpoints in this order, so the indices are fixed:

      0 = notification IN  (interrupt, EP3 IN)
      1 = bulk OUT         (EP1 OUT)
      2 = bulk IN          (EP2 IN)

  Bumping that order without updating the constants below silently sends the log into the
  void, so keep them adjacent.

  Host side
  ---------
  Linux/macOS: /dev/ttyACM0 (cdc_acm).  Windows: COMx via usbser.sys.
  115200 8N1 -- the baud rate is meaningless for a virtual port but some hosts insist on one.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/TimerLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>

//
// Upstream header clash, worked around rather than patched in place.
//
// Protocol/EFIUsbDevice.h includes <IndustryStandard/Usb.h> first and then
// <Protocol/EFIUsbEx.h>.  EFIUsbEx.h includes nothing itself and re-declares four names Usb.h
// has already defined, with different shapes:
//
//   USB_BOS_DESCRIPTOR                     (different struct body)
//   USB_INTERFACE_ASSOCIATION_DESCRIPTOR   (different struct body)
//   USB_DESC_TYPE_INTERFACE_ASSOCIATION    (0x0B vs 0x0b, same value, redefinition)
//   USB_DESC_TYPE_BOS                      (same value, redefinition)
//
// Renaming the names does not help -- the macro would apply to both headers and they would
// still collide.  Instead Usb.h is included first and EFIUsbEx.h is then suppressed by
// pre-defining its include guard, so Usb.h stays authoritative for all four.  Nothing this
// driver needs comes from EFIUsbEx.h: the descriptors used below (device, qualifier, config,
// interface, endpoint, string) all live in Usb.h.
//
// Patching the shared header would change what every other QcomPkg consumer compiles against,
// for a problem only this driver has.
//
#include <IndustryStandard/Usb.h>
#define __USB_EX_H__   // suppress Protocol/EFIUsbEx.h; see the note above

//
// The two names EFIUsbDevice.h needs from the suppressed header.  Both are pure USB-spec
// shapes, reproduced here so Usb.h stays the single source of truth for everything else.
//
#pragma pack(1)

typedef struct {
  UINT8  Length;
  UINT8  DescriptorType;
  UINT16 BcdUSB;
  UINT8  DeviceClass;
  UINT8  DeviceSubClass;
  UINT8  DeviceProtocol;
  UINT8  MaxPacketSize0;
  UINT8  NumConfigurations;
  UINT8  Reserved;
} HAOTIAN_DEVICE_QUALIFIER_DESC;

#pragma pack()

#define USB_DESC_TYPE_DEVICE_QUALIFIER  0x06

typedef HAOTIAN_DEVICE_QUALIFIER_DESC  USB_DEVICE_QUALIFIER_DESCRIPTOR;
typedef HAOTIAN_DEVICE_QUALIFIER_DESC  EFI_USB_DEVICE_QUALIFIER_DESCRIPTOR;

#include <Protocol/EFIUsbDevice.h>

#undef __USB_EX_H__

#include <Protocol/DevicePath.h>
#include <Protocol/DriverBinding.h>

#include "../../Library/DualSerialPortLib/DualSerialPortLib.h"

//
// Endpoint indices, in the order the endpoint descriptors are published below.
// See the file header -- these are descriptor-table positions, not hardware EP numbers.
//
#define HAOTIAN_EP_NOTIFY_IN  0
#define HAOTIAN_EP_BULK_OUT   1
#define HAOTIAN_EP_BULK_IN    2

#define CDC_ACM_VID                 0x18D1  // Google, matches the fastboot VID already on the wire
#define CDC_ACM_PID                 0xD00B  // distinct from fastboot (0xD00D) so hosts do not confuse them
#define CDC_ACM_BULK_MAX_PACKET     512
#define CDC_ACM_NOTIFY_MAX_PACKET   64
#define CDC_ACM_NOTIFY_INTERVAL     16     // bInterval, in 125us microframes for HS

//
// One bulk IN transfer per poll.  Must not exceed the endpoint's MaxPacketSize, and must stay
// within the buffer AllocateTransferBuffer() hands back.
//
#define LOG_CHUNK_SIZE 512

#pragma pack(1)

//
// Header functional descriptor (CDC 1.1 spec table 13).
//
typedef struct {
  UINT8  bFunctionLength;
  UINT8  bDescriptorType;
  UINT8  bDescriptorSubType;
  UINT16 bcdCDC;
} CDC_HEADER_DESC;

//
// Call management functional descriptor (CDC 1.1 spec table 15).
//
typedef struct {
  UINT8 bFunctionLength;
  UINT8 bDescriptorType;
  UINT8 bDescriptorSubType;
  UINT8 bmCapabilities;
  UINT8 bDataInterface;
} CDC_CALL_MGMT_DESC;

//
// Abstract control management functional descriptor (CDC 1.1 spec table 17).
//
typedef struct {
  UINT8 bFunctionLength;
  UINT8 bDescriptorType;
  UINT8 bDescriptorSubType;
  UINT8 bmCapabilities;
} CDC_ACM_DESC;

//
// Union functional descriptor (CDC 1.1 spec table 19).
//
typedef struct {
  UINT8 bFunctionLength;
  UINT8 bDescriptorType;
  UINT8 bDescriptorSubType;
  UINT8 bControlInterface;
  UINT8 bSubordinateInterface0;
} CDC_UNION_DESC;

//
// Notification sent on the interrupt IN endpoint (CDC 1.1 spec table 28).
//
typedef struct {
  UINT8  bmRequestType;
  UINT8  bNotificationType;
  UINT16 wValue;
  UINT16 wIndex;
  UINT16 wLength;
  UINT16 Data;
} CDC_SERIAL_STATE_NOTIFICATION;

//
// One configuration blob: config + interface + class descriptors + endpoints.
//
typedef struct {
  EFI_USB_CONFIG_DESCRIPTOR     Config;
  EFI_USB_INTERFACE_DESCRIPTOR  CommInterface;
  CDC_HEADER_DESC               Header;
  CDC_CALL_MGMT_DESC            CallMgmt;
  CDC_ACM_DESC                  Acm;
  CDC_UNION_DESC                Union;
  EFI_USB_ENDPOINT_DESCRIPTOR   NotifyIn;
  EFI_USB_INTERFACE_DESCRIPTOR  DataInterface;
  EFI_USB_ENDPOINT_DESCRIPTOR   BulkOut;
  EFI_USB_ENDPOINT_DESCRIPTOR   BulkIn;
} CDC_ACM_CONFIG_DESC;

#pragma pack()

//
// Driver context.  The log ring itself lives in DualSerialPortLib, not here.
//
typedef struct {
  EFI_USB_DEVICE_PROTOCOL  *UsbDevice;
  BOOLEAN                   Started;
  BOOLEAN                   HostConfigured;
  BOOLEAN                   TxBusy;
  BOOLEAN                   ReportedDrops;

  VOID                     *TxBuffer;
  UINTN                     TxBufferSize;
} HAOTIAN_CDC_ACM_CTX;

STATIC HAOTIAN_CDC_ACM_CTX  gCtx;

//
// String descriptors.
//
// EFI_USB_STRING_DESCRIPTOR declares String[1] -- a flexible tail, not a real array -- so
// initialising it with more than one character trips -Wexcess-initializers.  Each descriptor is
// therefore built as raw bytes (bLength, bDescriptorType, UTF-16LE) and cast at the point of
// use.  bLength must equal the byte count exactly: a host that sees a mismatch rejects the
// device with no useful diagnostic.
//
#pragma pack(1)

typedef struct {
  UINT8  Length;
  UINT8  DescriptorType;
  CHAR16 String[32];
} HAOTIAN_STRING_DESC;

#pragma pack()

//
// Index 0 is the language ID list, per USB 2.0 9.6.7.
//
STATIC HAOTIAN_STRING_DESC  mLangId = {
  4, USB_DESC_TYPE_STRING, { 0x0409, 0 }
};

STATIC HAOTIAN_STRING_DESC  mManufacturer = {
  // "Mu-Si" -> 2 + 5*2 = 12
  12, USB_DESC_TYPE_STRING, { 'M', 'u', '-', 'S', 'i', 0 }
};

STATIC HAOTIAN_STRING_DESC  mProduct = {
  // "haotian UEFI Log" -> 2 + 16*2 = 34
  34, USB_DESC_TYPE_STRING,
  { 'h', 'a', 'o', 't', 'i', 'a', 'n', ' ', 'U', 'E', 'F', 'I', ' ', 'L', 'o', 'g', 0 }
};

STATIC HAOTIAN_STRING_DESC  mSerialNumber = {
  // "haotian-log" -> 2 + 11*2 = 24
  24, USB_DESC_TYPE_STRING,
  { 'h', 'a', 'o', 't', 'i', 'a', 'n', '-', 'l', 'o', 'g', 0 }
};

STATIC EFI_USB_STRING_DESCRIPTOR  *mStrings[] = {
  (EFI_USB_STRING_DESCRIPTOR *)&mLangId,
  (EFI_USB_STRING_DESCRIPTOR *)&mManufacturer,
  (EFI_USB_STRING_DESCRIPTOR *)&mProduct,
  (EFI_USB_STRING_DESCRIPTOR *)&mSerialNumber
};

STATIC EFI_USB_DEVICE_DESCRIPTOR  mDeviceDescriptor = {
  sizeof (EFI_USB_DEVICE_DESCRIPTOR),   // Length
  USB_DESC_TYPE_DEVICE,                 // DescriptorType
  0x0200,                               // BcdUSB
  0x02,                                 // DeviceClass      = Communications and CDC Control
  0x00,                                 // DeviceSubClass
  0x00,                                 // DeviceProtocol
  64,                                   // MaxPacketSize0
  CDC_ACM_VID,                          // IdVendor
  CDC_ACM_PID,                          // IdProduct
  0x0100,                               // BcdDevice
  1,                                    // StrManufacturer
  2,                                    // StrProduct
  3,                                    // StrSerialNumber
  1                                     // NumConfigurations
};

STATIC HAOTIAN_DEVICE_QUALIFIER_DESC  mDeviceQualifier = {
  sizeof (HAOTIAN_DEVICE_QUALIFIER_DESC),
  USB_DESC_TYPE_DEVICE_QUALIFIER,
  0x0200,
  0x02,
  0x00,
  0x00,
  64,
  1,
  0
};

STATIC CDC_ACM_CONFIG_DESC  mConfigDesc;

/**
  Build the configuration descriptor tree.

  Endpoint order here defines the EndpointIndex values used by Send()/HandleEvent(), so the
  notification endpoint must stay first and bulk IN must stay last.  See HAOTIAN_EP_* above.
**/
STATIC
VOID
BuildConfigDescriptor (
  VOID
  )
{
  CDC_ACM_CONFIG_DESC  *D;

  D = &mConfigDesc;
  ZeroMem (D, sizeof (*D));

  //
  // Configuration: bus powered, 2 interfaces (comm + data), no remote wakeup.
  //
  D->Config.Length             = sizeof (EFI_USB_CONFIG_DESCRIPTOR);
  D->Config.DescriptorType     = USB_DESC_TYPE_CONFIG;
  D->Config.TotalLength        = sizeof (CDC_ACM_CONFIG_DESC);
  D->Config.NumInterfaces      = 2;
  D->Config.ConfigurationValue = 1;
  D->Config.Configuration      = 0;
  D->Config.Attributes         = 0x80;   // bus powered, no remote wakeup
  D->Config.MaxPower           = 50;     // 100 mA

  //
  // Interface 0: CDC control, subclass ACM, protocol AT commands (0x01).
  //
  D->CommInterface.Length            = sizeof (EFI_USB_INTERFACE_DESCRIPTOR);
  D->CommInterface.DescriptorType    = USB_DESC_TYPE_INTERFACE;
  D->CommInterface.InterfaceNumber   = 0;
  D->CommInterface.AlternateSetting  = 0;
  D->CommInterface.NumEndpoints      = 1;
  D->CommInterface.InterfaceClass    = 0x02;   // Communications and CDC Control
  D->CommInterface.InterfaceSubClass = 0x02;   // Abstract Control Model
  D->CommInterface.InterfaceProtocol = 0x01;   // AT commands
  D->CommInterface.Interface         = 0;

  //
  // Class-specific descriptors.  Order is fixed by CDC 1.1: header, call management, ACM, union.
  //
  D->Header.bFunctionLength    = sizeof (CDC_HEADER_DESC);
  D->Header.bDescriptorType    = 0x24;    // CS_INTERFACE
  D->Header.bDescriptorSubType = 0x00;    // Header
  D->Header.bcdCDC             = 0x0110;

  D->CallMgmt.bFunctionLength    = sizeof (CDC_CALL_MGMT_DESC);
  D->CallMgmt.bDescriptorType    = 0x24;
  D->CallMgmt.bDescriptorSubType = 0x01;  // Call Management
  D->CallMgmt.bmCapabilities     = 0x00;  // host handles call management, we do not
  D->CallMgmt.bDataInterface     = 1;

  D->Acm.bFunctionLength    = sizeof (CDC_ACM_DESC);
  D->Acm.bDescriptorType    = 0x24;
  D->Acm.bDescriptorSubType = 0x02;       // Abstract Control Management
  //
  // bmCapabilities bit0 = Set_Line_Coding/Clear_Comm_Feature/Set_Break,
  // bit1 = Set_Control_Line_State, bit2 = Serial_State notification.
  // All three are claimed; a host that sees bit2 missing will not poll the interrupt endpoint.
  //
  D->Acm.bmCapabilities  = 0x07;

  D->Union.bFunctionLength        = sizeof (CDC_UNION_DESC);
  D->Union.bDescriptorType        = 0x24;
  D->Union.bDescriptorSubType     = 0x06;   // Union
  D->Union.bControlInterface      = 0;
  D->Union.bSubordinateInterface0 = 1;

  //
  // Endpoint 0 in descriptor order: notification IN (interrupt).
  //
  D->NotifyIn.Length          = sizeof (EFI_USB_ENDPOINT_DESCRIPTOR);
  D->NotifyIn.DescriptorType  = USB_DESC_TYPE_ENDPOINT;
  D->NotifyIn.EndpointAddress = 0x80 | 0x03;                    // EP3 IN
  D->NotifyIn.Attributes      = USB_ENDPOINT_INTERRUPT;    // 0x03
  D->NotifyIn.MaxPacketSize   = CDC_ACM_NOTIFY_MAX_PACKET;
  D->NotifyIn.Interval        = CDC_ACM_NOTIFY_INTERVAL;

  //
  // Interface 1: CDC data.
  //
  D->DataInterface.Length            = sizeof (EFI_USB_INTERFACE_DESCRIPTOR);
  D->DataInterface.DescriptorType    = USB_DESC_TYPE_INTERFACE;
  D->DataInterface.InterfaceNumber   = 1;
  D->DataInterface.AlternateSetting  = 0;
  D->DataInterface.NumEndpoints      = 2;
  D->DataInterface.InterfaceClass    = 0x0A;   // CDC Data
  D->DataInterface.InterfaceSubClass = 0x00;
  D->DataInterface.InterfaceProtocol = 0x00;
  D->DataInterface.Interface         = 0;

  //
  // Endpoint 1 in descriptor order: bulk OUT.
  //
  D->BulkOut.Length          = sizeof (EFI_USB_ENDPOINT_DESCRIPTOR);
  D->BulkOut.DescriptorType  = USB_DESC_TYPE_ENDPOINT;
  D->BulkOut.EndpointAddress = 0x01;                             // EP1 OUT
  D->BulkOut.Attributes      = USB_ENDPOINT_BULK;           // 0x02
  D->BulkOut.MaxPacketSize   = CDC_ACM_BULK_MAX_PACKET;
  D->BulkOut.Interval        = 0;

  //
  // Endpoint 2 in descriptor order: bulk IN.  This is where the log goes.
  //
  D->BulkIn.Length          = sizeof (EFI_USB_ENDPOINT_DESCRIPTOR);
  D->BulkIn.DescriptorType  = USB_DESC_TYPE_ENDPOINT;
  D->BulkIn.EndpointAddress = 0x80 | 0x02;                       // EP2 IN
  D->BulkIn.Attributes      = USB_ENDPOINT_BULK;
  D->BulkIn.MaxPacketSize   = CDC_ACM_BULK_MAX_PACKET;
  D->BulkIn.Interval        = 0;
}

/**
  Queue a serial-state notification, telling the host DCD and DSR are asserted.

  Without this some hosts (notably Windows usbser.sys) refuse to open the port even though
  enumeration succeeded.
**/
STATIC
VOID
SendSerialStateNotification (
  IN HAOTIAN_CDC_ACM_CTX  *Ctx
  )
{
  EFI_STATUS                    Status;
  CDC_SERIAL_STATE_NOTIFICATION Notify;
  VOID                         *Buffer;

  if (Ctx->UsbDevice == NULL) {
    return;
  }

  Notify.bmRequestType     = 0xA1;    // device-to-host, class, interface
  Notify.bNotificationType = 0x20;    // SERIAL_STATE
  Notify.wValue            = 0;
  Notify.wIndex            = 0;       // interface 0
  Notify.wLength           = 2;
  Notify.Data              = 0x0003;  // bDCD | bDSR

  Status = Ctx->UsbDevice->AllocateTransferBuffer (sizeof (Notify), &Buffer);
  if (EFI_ERROR (Status)) {
    return;
  }

  CopyMem (Buffer, &Notify, sizeof (Notify));
  Ctx->UsbDevice->Send (HAOTIAN_EP_NOTIFY_IN, sizeof (Notify), Buffer);
}

/**
  Push whatever the shared ring holds out over the bulk IN endpoint.

  Called from the polling timer and after a transfer completes.  Only one transfer may be in
  flight per endpoint, hence TxBusy.
**/
STATIC
VOID
PumpTx (
  IN HAOTIAN_CDC_ACM_CTX  *Ctx
  )
{
  EFI_STATUS                Status;
  HAOTIAN_LOG_RING_HEADER  *Ring;
  CONST UINT8              *Payload;
  UINTN                     Chunk;
  UINTN                     First;

  //
  // Fixed physical address, not a symbol: the library that fills this ring is linked into every
  // module, so each module has its own copy of any library global and none of them is the one
  // the producer wrote to.  See DualSerialPortLib.h.
  //
  Ring = (HAOTIAN_LOG_RING_HEADER *)(UINTN)HAOTIAN_LOG_RING_BASE;

  if (Ctx->UsbDevice == NULL || !Ctx->Started || !Ctx->HostConfigured) {
    return;
  }

  //
  // Magic is the publish barrier the library sets last.  Without it the indices are not ours to
  // trust -- after a warm reboot this region can hold whatever the previous boot left behind.
  //
  if (Ring->Magic != HAOTIAN_LOG_RING_MAGIC || Ring->Size == 0) {
    return;
  }

  if (Ctx->TxBusy || Ring->Fill == 0) {
    return;
  }

  Chunk = Ring->Fill < LOG_CHUNK_SIZE ? Ring->Fill : LOG_CHUNK_SIZE;
  if (Chunk > Ring->Size) {
    Chunk = Ring->Size;
  }

  if (Ctx->TxBuffer == NULL) {
    Status = Ctx->UsbDevice->AllocateTransferBuffer (LOG_CHUNK_SIZE, &Ctx->TxBuffer);
    if (EFI_ERROR (Status)) {
      Ctx->TxBuffer = NULL;
      return;
    }

    Ctx->TxBufferSize = LOG_CHUNK_SIZE;
  }

  Payload = (CONST UINT8 *)(UINTN)(HAOTIAN_LOG_RING_BASE + HAOTIAN_LOG_RING_HEADER_SIZE);

  //
  // The ring can wrap, so a chunk may need two copies.
  //
  First = Chunk;
  if (Ring->Tail + Chunk > Ring->Size) {
    First = Ring->Size - Ring->Tail;
  }

  CopyMem (Ctx->TxBuffer, Payload + Ring->Tail, First);
  if (Chunk > First) {
    CopyMem ((UINT8 *)Ctx->TxBuffer + First, Payload, Chunk - First);
  }

  Status = Ctx->UsbDevice->Send (HAOTIAN_EP_BULK_IN, Chunk, Ctx->TxBuffer);
  if (EFI_ERROR (Status)) {
    return;
  }

  Ctx->TxBusy = TRUE;
  Ring->Tail  = (Ring->Tail + Chunk) % Ring->Size;
  Ring->Fill -= Chunk;
}

/**
  Drain USB events.

  Must run often: the framework reports state changes and transfer completions only through
  HandleEvent(), and a missed DeviceStateChange leaves the gadget stuck unconfigured.
**/
STATIC
VOID
DrainEvents (
  IN HAOTIAN_CDC_ACM_CTX  *Ctx
  )
{
  EFI_STATUS               Status;
  USB_DEVICE_EVENT         Event;
  UINTN                    DataSize;
  USB_DEVICE_EVENT_DATA    EventData;
  HAOTIAN_LOG_RING_HEADER  *Ring;

  if (Ctx->UsbDevice == NULL) {
    return;
  }

  while (TRUE) {
    DataSize = sizeof (EventData);
    Status   = Ctx->UsbDevice->HandleEvent (&Event, &DataSize, &EventData);
    if (EFI_ERROR (Status)) {
      break;
    }

    if (Event == UsbDeviceEventNoEvent) {
      break;
    }

    switch (Event) {
      case UsbDeviceEventDeviceStateChange:
        if (DataSize >= sizeof (USB_DEVICE_STATE) &&
            EventData.DeviceState == UsbDeviceStateConnected)
        {
          Ctx->HostConfigured = TRUE;

          //
          // Surface anything the ring had to drop while no host was listening -- a silent
          // gap in the log is worse than an explicit one.
          //
          Ring = (HAOTIAN_LOG_RING_HEADER *)(UINTN)HAOTIAN_LOG_RING_BASE;
          if (!Ctx->ReportedDrops && Ring->Magic == HAOTIAN_LOG_RING_MAGIC && Ring->Dropped != 0) {
            DEBUG ((DEBUG_WARN, "haotian CDC-ACM: %u bytes dropped before host attached\n",
                    (UINT32)Ring->Dropped));
            Ctx->ReportedDrops = TRUE;
          }

          SendSerialStateNotification (Ctx);
          PumpTx (Ctx);
        } else {
          Ctx->HostConfigured = FALSE;
          Ctx->TxBusy         = FALSE;
        }
        break;

      case UsbDeviceEventTransferNotification:
        if (DataSize >= sizeof (USB_DEVICE_TRANSFER_OUTCOME) &&
            EventData.TransferOutcome.EndpointIndex == HAOTIAN_EP_BULK_IN)
        {
          Ctx->TxBusy = FALSE;
          PumpTx (Ctx);
        }
        break;

      default:
        break;
    }
  }
}

/**
  Polling timer: drain events, then push whatever accumulated.

  A timer rather than a blocking wait because the producer (DualSerialPortLib) can fire from
  any context, including before this driver is loaded.
**/
STATIC
VOID
EFIAPI
CdcAcmPoll (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  HAOTIAN_CDC_ACM_CTX  *Ctx = (HAOTIAN_CDC_ACM_CTX *)Context;

  DrainEvents (Ctx);
  PumpTx (Ctx);
}

/**
  Probe the Qualcomm USB chain and report what exists.

  debug10 addition.  The chain is:

      UsbConfigDxe   installs gQcomUsbConfigProtocolGuid
      UsbInitDxe     creates the controller handle (CreateDeviceInstance)
      UsbfnDwc3Dxe   binds that handle and installs gEfiUsbfnIoProtocolGuid
      UsbDeviceDxe   consumes USBFN IO and installs gEfiUsbDeviceProtocolGuid

  On haotian the chain stops after UsbDeviceDxe reports "Failed to locate USB FN IO
  protocol", and UsbfnDwc3Dxe prints nothing at all -- it fails silently, or its DEBUG
  output is filtered.  The screen therefore cannot distinguish these cases:

    a) UsbInitDxe never created the controller handle (nothing to bind)
    b) the handle exists but no driver binding claims it (binding never dispatched)
    c) a binding claims it but Start() failed and installed nothing

  This probe answers all three without side effects: it only reads the handle database
  and calls Supported(), never Start().  Supported() is contractually side-effect free.

  Kept deliberately terse -- FVMAIN has under 4 KiB free, so every string here is paid
  for in the image.
**/
STATIC
VOID
ProbeGuid (
  IN CONST CHAR8  *Name,
  IN EFI_GUID     *Guid
  )
{
  EFI_STATUS  Status;
  EFI_HANDLE  *Handles;
  UINTN       Count;

  Handles = NULL;
  Count   = 0;

  Status = gBS->LocateHandleBuffer (ByProtocol, Guid, NULL, &Count, &Handles);
  DEBUG ((DEBUG_WARN, "haotian probe: %a %r n=%u\n", Name, Status, (UINT32)Count));

  if (Handles != NULL) {
    FreePool (Handles);
  }
}

/**
  Walk a device path looking for a vendor node carrying Guid.

  Hand-rolled instead of using DevicePathLib: pulling in the library for two node hops
  costs more FV space than the four lines it replaces.
**/
STATIC
BOOLEAN
DpHasVendor (
  IN EFI_DEVICE_PATH_PROTOCOL  *Dp,
  IN EFI_GUID                  *Guid
  )
{
  EFI_DEVICE_PATH_PROTOCOL  *Node;
  UINT16                     Length;

  if (Dp == NULL) {
    return FALSE;
  }

  for (Node = Dp; ; Node = (EFI_DEVICE_PATH_PROTOCOL *)((UINT8 *)Node + Length)) {
    Length = (UINT16)(Node->Length[0] | (Node->Length[1] << 8));
    if (Length < sizeof (EFI_DEVICE_PATH_PROTOCOL)) {
      return FALSE;   // malformed or end node; stop rather than spin
    }

    if (Node->Type == END_DEVICE_PATH_TYPE && Node->SubType == END_ENTIRE_DEVICE_PATH_SUBTYPE) {
      return FALSE;
    }

    if (((Node->Type == HARDWARE_DEVICE_PATH && Node->SubType == HW_VENDOR_DP) ||
         (Node->Type == MESSAGING_DEVICE_PATH && Node->SubType == MSG_VENDOR_DP)) &&
        Length >= sizeof (VENDOR_DEVICE_PATH))
    {
      if (CompareGuid (&((VENDOR_DEVICE_PATH *)Node)->Guid, Guid)) {
        return TRUE;
      }
    }
  }
}

/**
  Report how many driver bindings claim ControllerHandle.

  This is the discriminator between cases (b) and (c): a non-zero count with no USBFN IO
  on the handle means the binding is present and willing but was never Start()ed, i.e.
  nobody called ConnectController() on it.  A zero count means the binding is missing or
  rejected the handle.
**/
STATIC
VOID
ProbeSupported (
  IN EFI_HANDLE  ControllerHandle
  )
{
  EFI_STATUS                   Status;
  EFI_HANDLE                  *Handles;
  UINTN                        Count;
  UINTN                        Index;
  UINTN                        Claimed;
  EFI_DRIVER_BINDING_PROTOCOL *Binding;

  Handles = NULL;
  Count   = 0;
  Claimed = 0;

  Status = gBS->LocateHandleBuffer (ByProtocol, &gEfiDriverBindingProtocolGuid, NULL, &Count, &Handles);
  if (EFI_ERROR (Status) || Handles == NULL) {
    DEBUG ((DEBUG_WARN, "haotian probe: bindings %r\n", Status));
    return;
  }

  for (Index = 0; Index < Count; Index++) {
    Binding = NULL;
    if (EFI_ERROR (gBS->HandleProtocol (Handles[Index], &gEfiDriverBindingProtocolGuid, (VOID **)&Binding)) ||
        Binding == NULL)
    {
      continue;
    }

    if (Binding->Supported (Binding, ControllerHandle, NULL) == EFI_SUCCESS) {
      Claimed++;
    }
  }

  DEBUG ((DEBUG_WARN, "haotian probe: bindings n=%u, claim ctrl=%u\n", (UINT32)Count, (UINT32)Claimed));

  FreePool (Handles);
}

STATIC
VOID
ProbeUsbChain (
  VOID
  )
{
  EFI_STATUS                 Status;
  EFI_HANDLE                *Handles;
  UINTN                      Count;
  UINTN                      Index;
  UINTN                      Controllers;
  EFI_DEVICE_PATH_PROTOCOL  *Dp;
  VOID                      *Interface;

  //
  // What the chain has published so far.  Ordering matters for reading the result: the
  // first two are what UsbDeviceDxe needs, the rest are what UsbfnDwc3Dxe needs to build
  // its instance (PlatformInfo and MemCardInfo are both in its failure strings).
  //
  ProbeGuid ("USBFN-IO",   &gEfiUsbfnIoProtocolGuid);
  ProbeGuid ("USB-DEVICE", &gEfiUsbDeviceProtocolGuid);
  ProbeGuid ("USBCFG",     &gQcomUsbConfigProtocolGuid);
  ProbeGuid ("PLATINFO",   &gEfiPlatformInfoProtocolGuid);
  ProbeGuid ("MEMCARD",    &gEfiMemCardInfoProtocolGuid);
  ProbeGuid ("CHIPINFO",   &gEfiChipInfoProtocolGuid);

  //
  // The controller handle UsbInitDxe creates carries gUsbControllerInitGuid as a vendor
  // device path node -- that GUID is present in UsbConfigDxe.efi and declared in
  // QcomPkg.dec, and it is the only thing in the tree that identifies a USB controller
  // handle.  Finding zero of these is case (a).
  //
  Handles    = NULL;
  Count      = 0;
  Controllers = 0;

  Status = gBS->LocateHandleBuffer (ByProtocol, &gEfiDevicePathProtocolGuid, NULL, &Count, &Handles);
  if (EFI_ERROR (Status) || Handles == NULL) {
    DEBUG ((DEBUG_WARN, "haotian probe: devpath handles %r\n", Status));
    return;
  }

  for (Index = 0; Index < Count; Index++) {
    Dp = NULL;
    if (EFI_ERROR (gBS->HandleProtocol (Handles[Index], &gEfiDevicePathProtocolGuid, (VOID **)&Dp)) ||
        Dp == NULL)
    {
      continue;
    }

    if (!DpHasVendor (Dp, &gUsbControllerInitGuid)) {
      continue;
    }

    Controllers++;

    Interface = NULL;
    Status    = gBS->HandleProtocol (Handles[Index], &gEfiUsbfnIoProtocolGuid, &Interface);
    DEBUG ((DEBUG_WARN, "haotian probe: ctrl %p usbfnio %r\n", Handles[Index], Status));

    ProbeSupported (Handles[Index]);
  }

  DEBUG ((DEBUG_WARN, "haotian probe: usb ctrl handles n=%u\n", (UINT32)Controllers));

  FreePool (Handles);
}

/**
  Entry point.

  @param[in] ImageHandle  Image handle of this driver.
  @param[in] SystemTable  System table.

  @retval EFI_SUCCESS  Always.  Logging is best-effort: if the gadget cannot be brought up the
                       panel sink still works and the boot must continue.
**/
EFI_STATUS
EFIAPI
UefiMain (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS                Status;
  EFI_EVENT                 TimerEvent;
  VOID                      *ConfigArray[1];
  USB_DEVICE_DESCRIPTOR_SET DescSet;
  HAOTIAN_CDC_ACM_CTX       *Ctx;

  Ctx = &gCtx;
  ZeroMem (Ctx, sizeof (*Ctx));

  //
  // Run the probe before anything else, unconditionally.  It has no side effects, and its
  // whole purpose is to report on a chain that may not have produced the protocol this
  // driver waits for.
  //
  ProbeUsbChain ();

  Status = gBS->LocateProtocol (&gEfiUsbDeviceProtocolGuid, NULL, (VOID **)&Ctx->UsbDevice);
  if (EFI_ERROR (Status) || Ctx->UsbDevice == NULL) {
    DEBUG ((DEBUG_WARN, "haotian CDC-ACM: no EFI_USB_DEVICE_PROTOCOL (%r), log stays on panel only\n", Status));
    return EFI_SUCCESS;
  }

  BuildConfigDescriptor ();
  ConfigArray[0] = &mConfigDesc;

  ZeroMem (&DescSet, sizeof (DescSet));
  DescSet.DeviceDescriptor          = &mDeviceDescriptor;
  DescSet.Descriptors               = ConfigArray;
  DescSet.SSDeviceDescriptor        = NULL;
  DescSet.SSDescriptors             = NULL;
  DescSet.DeviceQualifierDescriptor = &mDeviceQualifier;
  DescSet.BinaryDeviceOjectStore    = NULL;
  DescSet.StringDescriptorCount     = ARRAY_SIZE (mStrings);
  DescSet.StringDescritors          = mStrings;

  //
  // StartEx takes the whole descriptor set and is the newer entry point; fall back to Start
  // for a framework that only implements the original revision.
  //
  if (Ctx->UsbDevice->StartEx != NULL) {
    Status = Ctx->UsbDevice->StartEx (&DescSet);
  } else {
    Status = Ctx->UsbDevice->Start (
                              &mDeviceDescriptor,
                              ConfigArray,
                              &mDeviceQualifier,
                              NULL,
                              ARRAY_SIZE (mStrings),
                              mStrings
                              );
  }

  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_WARN, "haotian CDC-ACM: Start failed (%r), log stays on panel only\n", Status));
    Ctx->UsbDevice = NULL;
    return EFI_SUCCESS;
  }

  Ctx->Started = TRUE;

  Status = gBS->CreateEvent (
                  EVT_TIMER | EVT_NOTIFY_SIGNAL,
                  TPL_CALLBACK,
                  CdcAcmPoll,
                  Ctx,
                  &TimerEvent
                  );
  if (!EFI_ERROR (Status)) {
    //
    // 1 ms: fast enough that a 512-byte chunk at full speed keeps up, slow enough not to
    // starve the drivers being debugged.
    //
    gBS->SetTimer (TimerEvent, TimerPeriodic, 10000);
  }

  DEBUG ((DEBUG_WARN, "haotian CDC-ACM: gadget up, VID %04x PID %04x, waiting for host\n",
          CDC_ACM_VID, CDC_ACM_PID));

  return EFI_SUCCESS;
}
