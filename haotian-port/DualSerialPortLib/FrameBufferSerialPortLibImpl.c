/** @file
  Rename shim for the framebuffer sink.

  FrameBufferSerialPortLib.c is compiled verbatim from upstream, but its entry points are
  named SerialPortInitialize/SerialPortWrite -- the same names DualSerialPortLib exports.  Two
  objects in one module cannot both define them, so this file renames the upstream ones at
  preprocessor level and provides the FrameBuffer* wrappers declared in FrameBufferSink.h.

  The upstream source is pulled in by #include rather than listed separately in [Sources], so
  the rename applies to it and nothing else.  Panel behaviour is unchanged.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

//
// Redirect the upstream entry points before its source is compiled.
//
#define SerialPortInitialize  UpstreamFrameBufferSerialPortInitialize
#define SerialPortWrite       UpstreamFrameBufferSerialPortWrite
#define SerialPortRead        UpstreamFrameBufferSerialPortRead
#define SerialPortPoll        UpstreamFrameBufferSerialPortPoll
#define SerialPortSetControl  UpstreamFrameBufferSerialPortSetControl
#define SerialPortGetControl  UpstreamFrameBufferSerialPortGetControl
#define SerialPortSetAttributes UpstreamFrameBufferSerialPortSetAttributes

#include "../../../../Silicon/Silicium/SiliciumPkg/Library/FrameBufferSerialPortLib/FrameBufferSerialPortLib.c"

#undef SerialPortInitialize
#undef SerialPortWrite
#undef SerialPortRead
#undef SerialPortPoll
#undef SerialPortSetControl
#undef SerialPortGetControl
#undef SerialPortSetAttributes

#include "FrameBufferSink.h"

RETURN_STATUS
EFIAPI
FrameBufferSerialPortInitialize (
  VOID
  )
{
  return UpstreamFrameBufferSerialPortInitialize ();
}

UINTN
EFIAPI
FrameBufferSerialPortWrite (
  IN UINT8  *Buffer,
  IN UINTN   NumberOfBytes
  )
{
  return UpstreamFrameBufferSerialPortWrite (Buffer, NumberOfBytes);
}
