/** @file
  UEFI-side "black box" for Mu-Silicium on Xiaomi 15 Pro (haotian).

  Why this exists
  ---------------
  On this device the UEFI itself leaves no trace at all:

    * the release build wires DebugLib to BaseDebugLibNull
      (SiliciumPkg.dsc.inc), so every DEBUG() is discarded;
    * there is no accessible UART;
    * USB host mode is broken on SM8750, so no keyboard;
    * the UEFI Shell is not in the FV, and the panel cannot be used to read
      a console without a human sitting in front of it.

  Therefore, when the machine goes black a couple of seconds after the boot
  manager hands over, there is no way to tell

      "the UEFI never got that far"
  apart from
      "the UEFI did its job and the kernel is the one that died".

  The in-RAM beacon in the kernel is no help either: its earliest write happens
  inside setup_arch(), i.e. after the whole EFI stub and early paging.

  What this driver does
  ---------------------
  It periodically rewrites small text files in the ROOT of a writable FAT volume:

      \haotian-ring.txt          DualSerialPortLib log ring (SEC onward)
      \haotian-uefi-trace.txt    heartbeat / stage / boot option / GOP
      \haotian-uefi-memmap.txt   full EFI memory map
      \haotian-imem.txt          kernel crash record read back from IMEM

  The last heartbeat in the trace file is thus the last moment the UEFI was
  alive, and an "ebs" record proves boot services were exited (the loader or
  the kernel took over).  The memory map matters because under UEFI the EFI
  memory map, not the device tree, is what tells the kernel where memory is.

  The ring dump is the most valuable of the four: DualSerialPortLib fills it from
  SEC onward, so it holds the SEC/PEI output that the panel scrolls past and that
  a USB gadget could never have carried (it enumerates long after those phases).

  Which volume
  ------------
  An ESP marker file is preferred when one exists.  haotian has none -- LUN0
  stops at sda34, so there is no sda35 to mount an ESP from -- so the driver falls
  back to the first FAT volume that accepts a write probe.  That fallback is the
  difference between this driver working and producing nothing: the boot log
  shows "Installed Fat filesystem on ...", i.e. the FAT stack is fine, and only
  the marker requirement was keeping every write from happening.

  Files go to the volume root rather than \EFI\BOOT\ for the same reason: FAT does
  not create intermediate directories on Open(), and on a volume with no ESP the
  \EFI\BOOT\ path does not exist.

  Read it back with:

      adb shell su -c 'mount -t vfat -o rw /dev/block/sdaN /mnt/haotianlog'
      adb shell cat /mnt/haotianlog/haotian-ring.txt

  Diagnostics only: remove the INF line from haotianPkg/haotian.dsc and
  haotianPkg/Include/DXE.inc to disable.

  Copyright (c) 2026. SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>

#include <Guid/EventGroup.h>
#include <Guid/GlobalVariable.h>

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>

#include <Protocol/GraphicsOutput.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/SimpleFileSystem.h>

//
// The DualSerialPortLib ring.  Including the library header here only pulls in the
// layout constants; no library code is linked, so there is no second ring instance.
//
#include "../../Library/DualSerialPortLib/DualSerialPortLib.h"

#define TRACE_PERIOD_MS   2000
#define TRACE_BUF_SIZE    8192
#define MEMMAP_BUF_SIZE   (32 * 1024)
#define MAX_IMAGE_PATHS   8
#define PATH_TEXT_SIZE    192

//
// Volumes are tried in this order; grub.cfg is unique to our ESP and is the
// best proof that we found the right FAT volume.
//
STATIC CHAR16  *mEspMarkers[] = {
  L"\\EFI\\BOOT\\grub.cfg",
  L"\\EFI\\BOOT\\BOOTAA64.EFI",
  L"\\EFI\\Linux",
  NULL
};

STATIC EFI_EVENT  mTimerEvent;
STATIC EFI_EVENT  mEbsEvent;
STATIC CHAR8      *mTraceBuf;
STATIC CHAR8      *mMemMapBuf;
STATIC UINTN      mHeartbeat;
STATIC BOOLEAN    mInWrite;
STATIC BOOLEAN    mEbsSeen;
//
// IMEM is written once, as soon as an ESP write actually succeeds. The entry
// point is too early for that on this platform (the ESP's block/simple-FS
// drivers are not dispatched yet, which is why the driver-load trace never
// lands), so the heartbeat retries until it sticks and EBS is the last chance.
//
STATIC BOOLEAN    mImemDumped;

/**
  Append to an ASCII buffer, clamping instead of overflowing.

  AsciiVSPrint() returns (UINTN)-1 when the output does not fit, which would
  otherwise make "Size - Used" underflow on the next call.

  @param[in] Buf   Destination buffer.
  @param[in] Used  Bytes already used in Buf.
  @param[in] Size  Size of Buf in bytes.
  @param[in] Fmt   Format string, EDK2 PrintLib syntax.

  @return New number of bytes used.
**/
STATIC
UINTN
AppendAscii (
  IN CHAR8        *Buf,
  IN UINTN        Used,
  IN UINTN        Size,
  IN CONST CHAR8  *Fmt,
  ...
  )
{
  VA_LIST  Marker;
  UINTN    Len;

  if (Used >= Size) {
    return Size;
  }

  VA_START (Marker, Fmt);
  Len = AsciiVSPrint (Buf + Used, Size - Used, Fmt, Marker);
  VA_END (Marker);

  if (Len == (UINTN)-1) {
    return Size;
  }

  return Used + Len;
}

/**
  Find a writable FAT volume to put the diagnostic files on.

  Preferred: the volume that carries our ESP payload, identified by a marker file.
  Fallback: any FAT volume at all.

  The fallback is what makes this driver work on haotian.  LUN0 stops at sda34, so
  there is no ESP and no marker file exists anywhere; requiring one meant every
  write below silently returned EFI_NOT_FOUND and the driver produced nothing on a
  device whose FAT stack is demonstrably fine ("Installed Fat filesystem on ..." in
  the boot log).  A diagnostics file is worth far more on whatever FAT volume the
  machine actually has than on no volume at all.

  @param[out] Root  Root directory handle of the matching volume.

  @retval EFI_SUCCESS  Root is valid and must be closed by the caller.
  @retval others       No FAT volume at all.
**/
STATIC
EFI_STATUS
FindEspRoot (
  OUT EFI_FILE_HANDLE  *Root
  )
{
  EFI_STATUS                       Status;
  EFI_HANDLE                       *Handles;
  UINTN                            HandleCount;
  UINTN                            Index;
  UINTN                            Marker;
  EFI_SIMPLE_FILE_SYSTEM_PROTOCOL  *Fs;
  EFI_FILE_HANDLE                  Volume;
  EFI_FILE_HANDLE                  Probe;

  Handles = NULL;
  Status  = gBS->LocateHandleBuffer (
                   ByProtocol,
                   &gEfiSimpleFileSystemProtocolGuid,
                   NULL,
                   &HandleCount,
                   &Handles
                   );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Pass 1: a volume carrying an ESP marker.  On a device that has an ESP this is
  // still the right answer, so it keeps priority.
  //
  for (Marker = 0; mEspMarkers[Marker] != NULL; Marker++) {
    for (Index = 0; Index < HandleCount; Index++) {
      Status = gBS->HandleProtocol (
                      Handles[Index],
                      &gEfiSimpleFileSystemProtocolGuid,
                      (VOID **)&Fs
                      );
      if (EFI_ERROR (Status)) {
        continue;
      }

      Status = Fs->OpenVolume (Fs, &Volume);
      if (EFI_ERROR (Status)) {
        continue;
      }

      Status = Volume->Open (Volume, &Probe, mEspMarkers[Marker], EFI_FILE_MODE_READ, 0);
      if (!EFI_ERROR (Status)) {
        Probe->Close (Probe);
        FreePool (Handles);
        *Root = Volume;
        return EFI_SUCCESS;
      }

      Volume->Close (Volume);
    }
  }

  //
  // Pass 2: no marker anywhere -- take the first volume that opens and accepts a
  // write probe.  OpenVolume succeeding is not enough on its own: a volume can be
  // mounted read-only, and finding that out here is much cheaper than discovering it
  // three files later.
  //
  for (Index = 0; Index < HandleCount; Index++) {
    Status = gBS->HandleProtocol (
                    Handles[Index],
                    &gEfiSimpleFileSystemProtocolGuid,
                    (VOID **)&Fs
                    );
    if (EFI_ERROR (Status)) {
      continue;
    }

    Status = Fs->OpenVolume (Fs, &Volume);
    if (EFI_ERROR (Status)) {
      continue;
    }

    Status = Volume->Open (
                      Volume,
                      &Probe,
                      L"\\haotian-probe.tmp",
                      EFI_FILE_MODE_CREATE | EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE,
                      0
                      );
    if (!EFI_ERROR (Status)) {
      Probe->Delete (Probe);
      FreePool (Handles);
      *Root = Volume;
      return EFI_SUCCESS;
    }

    Volume->Close (Volume);
  }

  FreePool (Handles);
  return EFI_NOT_FOUND;
}

/**
  Replace the contents of a file on the ESP.

  @param[in] Root    Root directory of the ESP.
  @param[in] Name    Full path from the root, e.g. L"\\EFI\\BOOT\\x.txt".
  @param[in] Text    ASCII payload.
  @param[in] Length  Payload length in bytes.

  @return Status of the last file operation.
**/
STATIC
EFI_STATUS
WriteFileOnEsp (
  IN EFI_FILE_HANDLE  Root,
  IN CHAR16           *Name,
  IN CHAR8            *Text,
  IN UINTN            Length
  )
{
  EFI_STATUS       Status;
  EFI_FILE_HANDLE  File;

  //
  // Delete first so the file cannot grow stale across boots; if it does not
  // exist yet the Open() simply fails and we go straight to create.
  //
  Status = Root->Open (Root, &File, Name, EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE, 0);
  if (!EFI_ERROR (Status)) {
    File->Delete (File);
  }

  Status = Root->Open (
                   Root,
                   &File,
                   Name,
                   EFI_FILE_MODE_CREATE | EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE,
                   0
                   );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = File->Write (File, &Length, Text);
  File->Flush (File);
  File->Close (File);
  return Status;
}

/**
  Format the boot option variables, which tell us which entry the BDS chose.

  @param[in] Buf   Destination buffer.
  @param[in] Used  Bytes already used in Buf.
  @param[in] Size  Size of Buf in bytes.

  @return New number of bytes used.
**/
STATIC
UINTN
AppendBootOption (
  IN CHAR8  *Buf,
  IN UINTN  Used,
  IN UINTN  Size
  )
{
  EFI_STATUS  Status;
  UINT16      Current;
  UINT16      Order[16];
  UINTN       DataSize;
  UINTN       Index;

  DataSize = sizeof (Current);
  Status   = gRT->GetVariable (
                    L"BootCurrent",
                    &gEfiGlobalVariableGuid,
                    NULL,
                    &DataSize,
                    &Current
                    );
  if (EFI_ERROR (Status)) {
    Used = AppendAscii (Buf, Used, Size, "BootCurrent=N/A (%r)\r\n", Status);
  } else {
    Used = AppendAscii (Buf, Used, Size, "BootCurrent=Boot%04x\r\n", Current);
  }

  DataSize = sizeof (Order);
  Status   = gRT->GetVariable (
                    L"BootOrder",
                    &gEfiGlobalVariableGuid,
                    NULL,
                    &DataSize,
                    Order
                    );
  if (EFI_ERROR (Status)) {
    Used = AppendAscii (Buf, Used, Size, "BootOrder=N/A (%r)\r\n", Status);
    return Used;
  }

  Used = AppendAscii (Buf, Used, Size, "BootOrder=");
  for (Index = 0; Index < DataSize / sizeof (UINT16); Index++) {
    Used = AppendAscii (Buf, Used, Size, "%sBoot%04x", (Index == 0) ? "" : ",", Order[Index]);
  }

  return AppendAscii (Buf, Used, Size, "\r\n");
}

/**
  Format every loaded image: this is what answers "did the UEFI actually load
  and start our bootloader?".

  @param[in] Buf   Destination buffer.
  @param[in] Used  Bytes already used in Buf.
  @param[in] Size  Size of Buf in bytes.

  @return New number of bytes used.
**/
STATIC
UINTN
AppendLoadedImages (
  IN CHAR8  *Buf,
  IN UINTN  Used,
  IN UINTN  Size
  )
{
  EFI_STATUS                 Status;
  EFI_HANDLE                 *Handles;
  UINTN                      HandleCount;
  UINTN                      Index;
  UINTN                      Printed;
  EFI_LOADED_IMAGE_PROTOCOL  *Image;
  CHAR16                     *Text;
  CHAR8                      Path[PATH_TEXT_SIZE];

  Handles = NULL;
  Status  = gBS->LocateHandleBuffer (
                   ByProtocol,
                   &gEfiLoadedImageProtocolGuid,
                   NULL,
                   &HandleCount,
                   &Handles
                   );
  if (EFI_ERROR (Status)) {
    return AppendAscii (Buf, Used, Size, "loaded-images=N/A (%r)\r\n", Status);
  }

  Used = AppendAscii (Buf, Used, Size, "loaded-images=%u\r\n", (UINT32)HandleCount);

  Printed = 0;
  for (Index = 0; (Index < HandleCount) && (Printed < MAX_IMAGE_PATHS); Index++) {
    Status = gBS->HandleProtocol (
                    Handles[Index],
                    &gEfiLoadedImageProtocolGuid,
                    (VOID **)&Image
                    );
    if (EFI_ERROR (Status) || (Image->FilePath == NULL)) {
      continue;
    }

    Text = ConvertDevicePathToText (Image->FilePath, TRUE, TRUE);
    if (Text == NULL) {
      continue;
    }

    Path[0] = '\0';
    if (!EFI_ERROR (UnicodeStrToAsciiStrS (Text, Path, sizeof (Path)))) {
      Used = AppendAscii (Buf, Used, Size, "  image[%u] %s\r\n", (UINT32)Printed, Path);
      Printed++;
    }

    FreePool (Text);
  }

  FreePool (Handles);
  return Used;
}

/**
  Format the EFI memory map.

  @param[in] Buf        Destination buffer.
  @param[in] Size       Size of Buf in bytes.
  @param[in] WithDetail TRUE to list every descriptor, FALSE for a summary.

  @return Bytes used.
**/
STATIC
UINTN
FormatMemoryMap (
  IN CHAR8    *Buf,
  IN UINTN    Size,
  IN BOOLEAN  WithDetail
  )
{
  EFI_STATUS             Status;
  UINTN                  MapSize;
  UINTN                  MapKey;
  UINTN                  DescSize;
  UINT32                 DescVer;
  UINTN                  Count;
  UINTN                  Index;
  UINTN                  Used;
  UINT64                 TotalPages;
  UINT64                 FreePages;
  EFI_MEMORY_DESCRIPTOR  *Map;
  EFI_MEMORY_DESCRIPTOR  *Desc;

  Used    = 0;
  MapSize = 0;

  //
  // First call is expected to fail with EFI_BUFFER_TOO_SMALL and fill MapSize.
  //
  gBS->GetMemoryMap (&MapSize, NULL, &MapKey, &DescSize, &DescVer);
  if (DescSize == 0) {
    return AppendAscii (Buf, Used, Size, "memmap=<no descriptor size>\r\n");
  }

  MapSize += 8 * DescSize;
  Map      = AllocatePool (MapSize);
  if (Map == NULL) {
    return AppendAscii (Buf, Used, Size, "memmap=<allocation of %u bytes failed>\r\n", (UINT32)MapSize);
  }

  Status = gBS->GetMemoryMap (&MapSize, Map, &MapKey, &DescSize, &DescVer);
  if (EFI_ERROR (Status)) {
    FreePool (Map);
    return AppendAscii (Buf, Used, Size, "memmap=<GetMemoryMap: %r>\r\n", Status);
  }

  Count      = MapSize / DescSize;
  TotalPages = 0;
  FreePages  = 0;

  Used = AppendAscii (
           Buf,
           Used,
           Size,
           "EFI memory map: %u descriptors (desc size %u, key 0x%lx)\r\n",
           (UINT32)Count,
           (UINT32)DescSize,
           (UINT64)MapKey
           );

  for (Index = 0; Index < Count; Index++) {
    Desc        = (EFI_MEMORY_DESCRIPTOR *)((UINT8 *)Map + (Index * DescSize));
    TotalPages += Desc->NumberOfPages;
    if (Desc->Type == EfiConventionalMemory) {
      FreePages += Desc->NumberOfPages;
    }

    if (WithDetail) {
      Used = AppendAscii (
               Buf,
               Used,
               Size,
               "  %016lx %8lu pages  type=%u attr=%016lx\r\n",
               Desc->PhysicalStart,
               (UINT64)Desc->NumberOfPages,
               (UINT32)Desc->Type,
               Desc->Attribute
               );
    }
  }

  Used = AppendAscii (
           Buf,
           Used,
           Size,
           "total %lu pages (%lu MiB), conventional %lu pages (%lu MiB)\r\n",
           TotalPages,
           (UINT64)(TotalPages >> 8),
           FreePages,
           (UINT64)(FreePages >> 8)
           );

  FreePool (Map);
  return Used;
}

/**
  Rewrite the heartbeat/state file.

  @param[in] Stage  Short stage label, e.g. "driver-load", "heartbeat", "ebs".
**/
STATIC
VOID
WriteTraceFile (
  IN CONST CHAR8  *Stage
  )
{
  EFI_STATUS                    Status;
  EFI_FILE_HANDLE               Root;
  EFI_TIME                      Time;
  UINT64                        Monotonic;
  EFI_GRAPHICS_OUTPUT_PROTOCOL  *Gop;
  UINTN                         Used;

  if (mInWrite) {
    return;
  }

  mInWrite = TRUE;

  Status = FindEspRoot (&Root);
  if (EFI_ERROR (Status)) {
    mInWrite = FALSE;
    return;
  }

  Used = 0;
  Used = AppendAscii (
           mTraceBuf,
           Used,
           TRACE_BUF_SIZE,
           "haotian UEFI trace (UefiTraceDxe v1)\r\n"
           "stage=%s heartbeat=%u\r\n",
           Stage,
           (UINT32)mHeartbeat
           );

  Monotonic = 0;
  gBS->GetNextMonotonicCount (&Monotonic);
  Used      = AppendAscii (mTraceBuf, Used, TRACE_BUF_SIZE, "monotonic=%lu\r\n", Monotonic);

  Status = gRT->GetTime (&Time, NULL);
  if (EFI_ERROR (Status)) {
    Used = AppendAscii (mTraceBuf, Used, TRACE_BUF_SIZE, "rtc=N/A (%r)\r\n", Status);
  } else {
    Used = AppendAscii (
             mTraceBuf,
             Used,
             TRACE_BUF_SIZE,
             "rtc=%04u-%02u-%02u %02u:%02u:%02u\r\n",
             Time.Year,
             Time.Month,
             Time.Day,
             Time.Hour,
             Time.Minute,
             Time.Second
             );
  }

  Status = gBS->LocateProtocol (&gEfiGraphicsOutputProtocolGuid, NULL, (VOID **)&Gop);
  if (!EFI_ERROR (Status) && (Gop->Mode != NULL) && (Gop->Mode->Info != NULL)) {
    Used = AppendAscii (
             mTraceBuf,
             Used,
             TRACE_BUF_SIZE,
             "gop=%ux%u fb=0x%lx size=0x%lx\r\n",
             (UINT32)Gop->Mode->Info->HorizontalResolution,
             (UINT32)Gop->Mode->Info->VerticalResolution,
             (UINT64)Gop->Mode->FrameBufferBase,
             (UINT64)Gop->Mode->FrameBufferSize
             );
  } else {
    Used = AppendAscii (mTraceBuf, Used, TRACE_BUF_SIZE, "gop=N/A\r\n");
  }

  Used = AppendBootOption (mTraceBuf, Used, TRACE_BUF_SIZE);
  Used = AppendLoadedImages (mTraceBuf, Used, TRACE_BUF_SIZE);

  //
  // Only append the memory map summary if there is clearly room left; the
  // AppendAscii() clamping would otherwise be fed a saturated offset.
  //
  if (Used < (TRACE_BUF_SIZE - 256)) {
    Used += FormatMemoryMap (mTraceBuf + Used, TRACE_BUF_SIZE - Used, FALSE);
  }

  //
  // Non-fatal: the heartbeat already went out, the file may just stay short.
  //
  WriteFileOnEsp (Root, L"\\haotian-uefi-trace.txt", mTraceBuf, Used);

  Root->Close (Root);
  mInWrite = FALSE;
}

/**
  Write the DualSerialPortLib ring to the volume as text.

  This is the single most valuable file this driver produces, and the reason the
  FAT fallback above is worth having.  The ring is filled from SEC onward by
  DualSerialPortLib, so it holds the SEC/PEI output that the panel scrolls past
  and that no serial gadget could have carried anyway (it enumerates long after
  those phases are over).  Dumping it needs no USB at all.

  The ring is a byte stream, not text: it carries \n line ends and whatever bytes
  the DebugLib formatter emitted.  Control bytes are folded to '.' except CR/LF/TAB,
  which keeps the file readable with "cat" while preserving the line structure.
**/
STATIC
VOID
WriteRingFile (
  VOID
  )
{
  EFI_STATUS                 Status;
  EFI_FILE_HANDLE            Root;
  HAOTIAN_LOG_RING_HEADER    *Ring;
  UINT8                      *Payload;
  UINT8                      *Text;
  UINTN                       RingSize;
  UINTN                       Fill;
  UINTN                       Tail;
  UINTN                       Index;
  UINTN                       Out;
  UINT8                       Ch;
  UINTN                       Length;

  Ring = (HAOTIAN_LOG_RING_HEADER *)(UINTN)HAOTIAN_LOG_RING_BASE;

  //
  // Same guard the library uses.  Without the magic the region is either stale from
  // a previous boot or belongs to something else entirely, and the indices would
  // send us reading outside the payload.
  //
  if (Ring->Magic != HAOTIAN_LOG_RING_MAGIC) {
    return;
  }

  RingSize = Ring->Size;
  Fill     = Ring->Fill;
  Tail     = Ring->Tail;

  if ((RingSize == 0) || (RingSize > (HAOTIAN_LOG_RING_SIZE - HAOTIAN_LOG_RING_HEADER_SIZE))) {
    return;
  }

  Payload = (UINT8 *)(UINTN)(HAOTIAN_LOG_RING_BASE + HAOTIAN_LOG_RING_HEADER_SIZE);

  //
  // +1 so a trailing NUL always fits; the ring itself can legitimately be full.
  //
  Text = AllocatePool (RingSize + 1);
  if (Text == NULL) {
    return;
  }

  Out = 0;
  for (Index = 0; Index < Fill; Index++) {
    Ch = Payload[(Tail + Index) % RingSize];
    if ((Ch == '\n') || (Ch == '\r') || (Ch == '\t') || ((Ch >= 0x20) && (Ch <= 0x7e))) {
      Text[Out++] = Ch;
    } else {
      Text[Out++] = '.';
    }
  }

  Text[Out] = '\0';

  Status = FindEspRoot (&Root);
  if (!EFI_ERROR (Status)) {
    Length = Out;
    WriteFileOnEsp (Root, L"\\haotian-ring.txt", (CHAR8 *)Text, Length);
    Root->Close (Root);
  }

  FreePool (Text);
}

/**
  Rewrite the full memory map file.
**/
STATIC
VOID
WriteMemMapFile (
  VOID
  )
{
  EFI_STATUS       Status;
  EFI_FILE_HANDLE  Root;
  UINTN            Used;

  if (mInWrite) {
    return;
  }

  mInWrite = TRUE;

  Status = FindEspRoot (&Root);
  if (EFI_ERROR (Status)) {
    mInWrite = FALSE;
    return;
  }

  Used = FormatMemoryMap (mMemMapBuf, MEMMAP_BUF_SIZE, TRUE);
  WriteFileOnEsp (Root, L"\\haotian-uefi-memmap.txt", mMemMapBuf, Used);

  Root->Close (Root);
  mInWrite = FALSE;
}

//
// The kernel's arch/arm64/kernel/haotian-imem.c writes a 1504-byte record at
// 0x14680a20 -- the one hole in the vendor qcom,msm-imem layout (see that
// file for the full map). IMEM is SRAM that survives a warm reset, and the
// next boot's bootloader only reads restart_reason from 0x65c, so a dump taken
// here on the boot *after* a crash is the previous kernel's last words.
//
// The window is already mapped by MemoryMapLib's IMEM_Base entry, so this is
// a plain load, no mapping of our own.
//
#define HAOTIAN_IMEM_BASE   0x14680000ULL
#define HAOTIAN_IMEM_OFF    0xA20U
#define HAOTIAN_IMEM_LEN    0x5E0U
#define HAOTIAN_IMEM_MAGIC  0x314D4944U   /* "DIM1", little endian */
#define IMEM_BUF_SIZE    8192

/**
  Dump the kernel's IMEM crash record to the ESP as text.

  Text on purpose: reading it back then needs nothing but "cat". The magic
  distinguishes "the kernel never got as far as writing" from "the window was
  reused by something else".
**/
STATIC
EFI_STATUS
WriteImemFile (
  IN CONST CHAR8  *When
  )
{
  EFI_STATUS       Status;
  EFI_FILE_HANDLE  Root;
  CHAR8            *Buf;
  CHAR8            Stages[129];
  UINT8            Rec[HAOTIAN_IMEM_LEN];
  UINT32           Magic, Flags, Seq, TextLen;
  UINTN            Used, Index, Col;
  CHAR8            Ch;

  Buf = AllocateZeroPool (IMEM_BUF_SIZE);
  if (Buf == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  for (Index = 0; Index < HAOTIAN_IMEM_LEN; Index++) {
    Rec[Index] = ((volatile UINT8 *)(UINTN)(HAOTIAN_IMEM_BASE + HAOTIAN_IMEM_OFF))[Index];
  }

  CopyMem (&Magic, &Rec[0], sizeof (Magic));
  CopyMem (&Flags, &Rec[4], sizeof (Flags));
  CopyMem (&Seq, &Rec[8], sizeof (Seq));
  CopyMem (&TextLen, &Rec[12], sizeof (TextLen));

  CopyMem (Stages, &Rec[16], 128);
  Stages[128] = '\0';

  Used = AppendAscii (
           Buf, 0, IMEM_BUF_SIZE,
           "dada IMEM record @0x%lx (dumped at %a, heartbeat=%u)\r\n",
           (UINT64)(HAOTIAN_IMEM_BASE + HAOTIAN_IMEM_OFF),
           When,
           mHeartbeat
           );
  Used = AppendAscii (
           Buf, Used, IMEM_BUF_SIZE,
           "magic=0x%08x (%a) flags=0x%x seq=%u len=%u\r\n",
           Magic,
           (Magic == HAOTIAN_IMEM_MAGIC) ? "DIM1 ok" : "NOT A RECORD",
           Flags,
           Seq,
           TextLen
           );

  Used = AppendAscii (Buf, Used, IMEM_BUF_SIZE, "raw:");
  for (Index = 0; Index < 32; Index++) {
    if ((Index % 8) == 0) {
      Used = AppendAscii (Buf, Used, IMEM_BUF_SIZE, "\r\n  %04x ", (UINT32)Index);
    }

    Used = AppendAscii (Buf, Used, IMEM_BUF_SIZE, "%02x ", Rec[Index]);
  }

  Used = AppendAscii (Buf, Used, IMEM_BUF_SIZE, "\r\n");

  if (Magic != HAOTIAN_IMEM_MAGIC) {
    Used = AppendAscii (
             Buf, Used, IMEM_BUF_SIZE,
             "no kernel record: the window holds something else\r\n"
             );
  } else {
    Used = AppendAscii (Buf, Used, IMEM_BUF_SIZE, "stages: %a\r\n", Stages);

    if (TextLen > (HAOTIAN_IMEM_LEN - 144)) {
      TextLen = HAOTIAN_IMEM_LEN - 144;
    }

    Used = AppendAscii (
             Buf, Used, IMEM_BUF_SIZE,
             "--- text (%u bytes) ---\r\n", TextLen
             );

    Col = 0;
    for (Index = 0; Index < TextLen; Index++) {
      Ch = (CHAR8)Rec[144 + Index];
      if (Ch == '\n') {
        Used = AppendAscii (Buf, Used, IMEM_BUF_SIZE, "\r\n");
        Col  = 0;
        continue;
      }

      if ((Ch < 0x20) || (Ch > 0x7e)) {
        Ch = '.';
      }

      Used = AppendAscii (Buf, Used, IMEM_BUF_SIZE, "%c", Ch);
      if (++Col >= 160) {
        Used = AppendAscii (Buf, Used, IMEM_BUF_SIZE, "\r\n");
        Col  = 0;
      }
    }

    if (Col != 0) {
      Used = AppendAscii (Buf, Used, IMEM_BUF_SIZE, "\r\n");
    }

    Used = AppendAscii (Buf, Used, IMEM_BUF_SIZE, "--- end ---\r\n");
  }

  Status = FindEspRoot (&Root);
  if (!EFI_ERROR (Status)) {
    Status = WriteFileOnEsp (Root, L"\\haotian-imem.txt", Buf, Used);
    Root->Close (Root);
  }

  FreePool (Buf);
  return Status;
}

/**
  Periodic heartbeat.  Whatever the boot does after this, the file on the ESP
  now tells us how far the UEFI got.

  @param[in] Event    Unused.
  @param[in] Context  Unused.
**/
STATIC
VOID
EFIAPI
UefiTraceTimerNotify (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  mHeartbeat++;
  WriteTraceFile ("heartbeat");

  //
  // The ring keeps growing for as long as anything logs, so re-dump it on every
  // tick rather than once: the copy that matters is the last one that landed.
  //
  WriteRingFile ();

  if (!mImemDumped && !EFI_ERROR (WriteImemFile ("tick"))) {
    mImemDumped = TRUE;
  }
}

/**
  Boot services are about to be torn down: the loader (GRUB) or the kernel's
  EFI stub is taking over.  Record it, then stop the heartbeat.

  @param[in] Event    Unused.
  @param[in] Context  Unused.
**/
STATIC
VOID
EFIAPI
UefiTraceEbsNotify (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  if (mEbsSeen) {
    return;
  }

  mEbsSeen = TRUE;

  if (mTimerEvent != NULL) {
    gBS->SetTimer (mTimerEvent, TimerCancel, 0);
  }

  WriteTraceFile ("ebs");
  WriteMemMapFile ();
  WriteRingFile ();

  if (!mImemDumped) {
    WriteImemFile ("ebs");
  }
}

/**
  Driver entry point: take an early first snapshot and start the heartbeat.

  @param[in] ImageHandle  Unused.
  @param[in] SystemTable  Unused.

  @retval EFI_SUCCESS  Always; diagnostics must never break the boot.
**/
EFI_STATUS
EFIAPI
UefiTraceDxeEntryPoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  mTraceBuf  = AllocateZeroPool (TRACE_BUF_SIZE);
  mMemMapBuf = AllocateZeroPool (MEMMAP_BUF_SIZE);
  if ((mTraceBuf == NULL) || (mMemMapBuf == NULL)) {
    if (mTraceBuf != NULL) {
      FreePool (mTraceBuf);
    }

    if (mMemMapBuf != NULL) {
      FreePool (mMemMapBuf);
    }

    return EFI_SUCCESS;
  }

  WriteTraceFile ("driver-load");
  WriteMemMapFile ();

  //
  // Before anything else can reuse IMEM: this is the previous boot's kernel
  // record, not ours. Usually too early for the ESP to exist, in which case
  // the heartbeat below retries.
  //
  if (!EFI_ERROR (WriteImemFile ("entry"))) {
    mImemDumped = TRUE;
  }

  Status = gBS->CreateEvent (
                  EVT_TIMER | EVT_NOTIFY_SIGNAL,
                  TPL_CALLBACK,
                  UefiTraceTimerNotify,
                  NULL,
                  &mTimerEvent
                  );
  if (!EFI_ERROR (Status)) {
    gBS->SetTimer (mTimerEvent, TimerPeriodic, TRACE_PERIOD_MS * 10000);
  }

  //
  // EVT_SIGNAL_EXIT_BOOT_SERVICES can only be created through CreateEventEx().
  //
  gBS->CreateEventEx (
         EVT_NOTIFY_SIGNAL,
         TPL_CALLBACK,
         UefiTraceEbsNotify,
         NULL,
         &gEfiEventExitBootServicesGuid,
         &mEbsEvent
         );

  return EFI_SUCCESS;
}
