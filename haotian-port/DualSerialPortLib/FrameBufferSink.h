/** @file
  Internal declarations for the framebuffer sink.

  DualSerialPortLib wraps FrameBufferSerialPortLib, but both declare LIBRARY_CLASS =
  SerialPortLib, and EDK2 will not let one library instance depend on another instance of the
  same class -- the resolver would either recurse or pick the wrapper for the inner call.

  So the upstream implementation is compiled in under a different library class name
  (FrameBufferSerialPortLibImpl, see FrameBufferSerialPortLibImpl.inf), and these are the
  entry points that wrapper provides.  The panel behaviour is byte-for-byte upstream's; only
  the class name differs.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef FRAME_BUFFER_SINK_H_
#define FRAME_BUFFER_SINK_H_

#include <Base.h>

RETURN_STATUS
EFIAPI
FrameBufferSerialPortInitialize (
  VOID
  );

UINTN
EFIAPI
FrameBufferSerialPortWrite (
  IN UINT8  *Buffer,
  IN UINTN   NumberOfBytes
  );

#endif // FRAME_BUFFER_SINK_H_
