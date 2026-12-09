/** @file
  Shared ring buffer between DualSerialPortLib and UsbCdcAcmDxe.

  The ring lives at a FIXED PHYSICAL ADDRESS, taken from the "Log_Ring" entry in the haotian
  memory map.  That is deliberate, and both of the obvious alternatives are wrong here:

  - A library global does not work.  A library is linked into every module, so each module gets
    its own copy of the data, and the driver would drain a buffer that nobody ever wrote to.
  - A pool allocation does not work either.  SerialPortInitialize() runs in SEC, where there is
    no UEFI heap -- PrePiMemoryAllocationLib has nothing to hand out, and asking it for 256 KiB
    fails or corrupts memory.  On this platform that surfaced as an assert inside
    CpuExceptionHandlerLib, which calls SerialPortInitialize() at SecPeiCpuException.c:78.

  A fixed address is reachable from SEC, identical in every module, and survives the whole boot.

  Both sides must agree that Head/Fill are producer-owned (the library moves them) and Tail is
  consumer-owned (the driver moves it).  Nothing else writes the buffer.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef DUAL_SERIAL_PORT_LIB_H_
#define DUAL_SERIAL_PORT_LIB_H_

#include <Base.h>

//
// Must match the "Log_Ring" entry in Platforms/Xiaomi/haotianPkg/Library/MemoryMapLib.
//
#define HAOTIAN_LOG_RING_BASE  0xA3900000
#define HAOTIAN_LOG_RING_SIZE  0x00040000

//
// Ring header sits at the front of the region; the payload follows it.
//
// The header is what makes this usable from a fixed address: the library cannot rely on a
// constructor having run, so it initialises the header lazily and the driver checks a magic
// value before trusting any of the indices.
//
#define HAOTIAN_LOG_RING_MAGIC  0x4C47524F4841555FULL  // "UAFHO RGL" - "HAOTIAN UEFI LOG" scrambled

typedef struct {
  UINT64  Magic;      // HAOTIAN_LOG_RING_MAGIC once initialised
  UINTN   Size;       // payload capacity in bytes
  UINTN   Head;       // producer write index, owned by DualSerialPortLib
  UINTN   Tail;       // consumer read index, owned by UsbCdcAcmDxe
  UINTN   Fill;       // bytes currently buffered, owned by DualSerialPortLib
  UINTN   Dropped;    // bytes lost to overflow, reported once a host attaches
} HAOTIAN_LOG_RING_HEADER;

#define HAOTIAN_LOG_RING_HEADER_SIZE  ((sizeof (HAOTIAN_LOG_RING_HEADER) + 0xFFF) & ~0xFFFULL)

#endif // DUAL_SERIAL_PORT_LIB_H_
