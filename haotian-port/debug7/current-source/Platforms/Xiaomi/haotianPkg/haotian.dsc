##
#  Copyright (c) 2011 - 2022, ARM Limited. All rights reserved.
#  Copyright (c) 2014, Linaro Limited. All rights reserved.
#  Copyright (c) 2015 - 2020, Intel Corporation. All rights reserved.
#  Copyright (c) 2018, Bingxing Wang. All rights reserved.
#  Copyright (c) Microsoft Corporation.
#
#  SPDX-License-Identifier: BSD-2-Clause-Patent
##

################################################################################
#
# Defines Section - statements that will be processed to create a Makefile.
#
################################################################################
[Defines]
  PLATFORM_NAME                  = haotian
  PLATFORM_GUID                  = 5A3C8E1B-7D2F-4F96-A1E3-9B4C6D8F2A5F
  PLATFORM_VERSION               = 0.1
  DSC_SPECIFICATION              = 0x00010005
  OUTPUT_DIRECTORY               = Build/haotianPkg
  SUPPORTED_ARCHITECTURES        = AARCH64
  BUILD_TARGETS                  = RELEASE|DEBUG
  SKUID_IDENTIFIER               = DEFAULT
  FLASH_DEFINITION               = haotianPkg/haotian.fdf
  USE_CUSTOM_DISPLAY_DRIVER      = 0

  #
  # 0 = SM8750-AB
  # 1 = SM8750-3-AB
  # 2 = SM8750-AC
  #
  SOC_TYPE                       = 0

!include PakalaPkg/PakalaPkg.dsc.inc

[PcdsFixedAtBuild]
  #
  # DDR Memory
  #
  gArmTokenSpaceGuid.PcdSystemMemoryBase|0x80000000

  #
  # UEFI Stack
  #
  gArmPlatformTokenSpaceGuid.PcdCPUCoresStackBase|0xA760D000
  gArmPlatformTokenSpaceGuid.PcdCPUCorePrimaryStackSize|0x40000

  #
  # SMBIOS
  #
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemManufacturer|"Xiaomi"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemModel|"15 Pro"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemRetailModel|"haotian"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemRetailSku|"2410DPN6CC"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemBoardModel|"sun"

  #
  # Simple Frame Buffer
  #
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferWidth|1440
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferHeight|3200
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferColorDepth|32

  #
  # Platform PEI
  #
  gQcomPkgTokenSpaceGuid.PcdPlatformType|"LA"

[LibraryClasses]
  #
  # Memory Libraries
  #
  MemoryMapLib|haotianPkg/Library/MemoryMapLib/MemoryMapLib.inf

  #
  # QCOM Libraries
  #
  ConfigurationMapLib|haotianPkg/Library/ConfigurationMapLib/ConfigurationMapLib.inf

  #
  # Dual-sink serial log: panel (upstream FrameBufferSerialPortLib, unchanged) + USB CDC-ACM.
  #
  # SiliciumPkg.dsc.inc picks SerialPortLib by TARGET and would give DEBUG the plain
  # framebuffer library.  Overriding here routes every DEBUG() byte through the wrapper, which
  # keeps the panel output identical and additionally buffers it for UsbCdcAcmDxe to drain.
  #
  # Only DEBUG: a RELEASE image must not carry a debug gadget, and the Null sink is what keeps
  # it quiet.
  #
!if $(TARGET) == DEBUG
  SerialPortLib|haotianPkg/Library/DualSerialPortLib/DualSerialPortLib.inf
  FrameBufferSerialPortLibImpl|haotianPkg/Library/DualSerialPortLib/FrameBufferSerialPortLibImpl.inf
!endif

[Components]
  #
  # Drains the DualSerialPortLib ring out over a CDC-ACM gadget.  Produces no log of its own;
  # it only moves bytes the library already buffered.  The DXE dependency below, rather than
  # this file position, is what orders it after the Qualcomm USB controller initialization.
  #
  haotianPkg/Drivers/UsbCdcAcmDxe/UsbCdcAcmDxe.inf

  #
  # Drivers
  #
  haotianPkg/Drivers/PmicKeysDxe/PmicKeysDxe.inf
  haotianPkg/Drivers/UefiTraceDxe/UefiTraceDxe.inf

  #
  # ACPI Tables
  #
  haotianPkg/AcpiTables/AcpiTables.inf
