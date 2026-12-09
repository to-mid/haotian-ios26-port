  INF MdeModulePkg/Core/Dxe/DxeMain.inf
  INF MdeModulePkg/Universal/PCD/Dxe/Pcd.inf

  INF Binaries/haotian/QcomPkg/Drivers/EnvDxe/EnvDxeEnhanced.inf

  INF MdeModulePkg/Universal/ReportStatusCodeRouter/RuntimeDxe/ReportStatusCodeRouterRuntimeDxe.inf
  INF MdeModulePkg/Universal/StatusCodeHandler/RuntimeDxe/StatusCodeHandlerRuntimeDxe.inf
  INF ArmPkg/Drivers/CpuDxe/CpuDxe.inf
  INF MdeModulePkg/Core/RuntimeDxe/RuntimeDxe.inf
  INF MdeModulePkg/Universal/SecurityStubDxe/SecurityStubDxe.inf

  INF Binaries/haotian/QcomPkg/Drivers/ShmBridgeDxe/ShmBridgeDxeLA.inf
  INF Binaries/haotian/QcomPkg/Drivers/TzDxe/ScmDxeCompat.inf
  INF Binaries/haotian/QcomPkg/Drivers/TzDxe/TzDxeLA.inf

  INF MdeModulePkg/Universal/WatchdogTimerDxe/WatchdogTimer.inf
  INF MdeModulePkg/Universal/CapsuleRuntimeDxe/CapsuleRuntimeDxe.inf
  INF MdeModulePkg/Universal/Variable/RuntimeDxe/VariableRuntimeDxe.inf
  INF EmbeddedPkg/EmbeddedMonotonicCounter/EmbeddedMonotonicCounter.inf
  INF MdeModulePkg/Universal/ResetSystemRuntimeDxe/ResetSystemRuntimeDxe.inf
  INF EmbeddedPkg/RealTimeClockRuntimeDxe/RealTimeClockRuntimeDxe.inf
  INF EmbeddedPkg/MetronomeDxe/MetronomeDxe.inf
  INF MdeModulePkg/Universal/HiiDatabaseDxe/HiiDatabaseDxe.inf
  INF ArmPkg/Drivers/ArmGicDxe/ArmGicDxe.inf
  INF ArmPkg/Drivers/TimerDxe/TimerDxe.inf

  INF Binaries/haotian/QcomPkg/Drivers/ChipInfoDxe/ChipInfoDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/PlatformInfoDxe/PlatformInfoDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/DALSYSDxe/DALSYSDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/HALIOMMUDxe/HALIOMMUDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/HWIODxe/HWIODxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/I2CDxe/I2CDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/TLMMDxe/TLMMDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/QupDxe/QupDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/PmicDxe/PmicDxeLa.inf

  INF Binaries/haotian/MdeModulePkg/Universal/DevicePathDxe/DevicePathDxe.inf
  INF Binaries/haotian/MdeModulePkg/Universal/Disk/DiskIoDxe/DiskIoDxe.inf
  INF Binaries/haotian/MdeModulePkg/Universal/Disk/PartitionDxe/PartitionDxe.inf
  INF FatPkg/EnhancedFatDxe/Fat.inf
  INF MdeModulePkg/Universal/Disk/UnicodeCollation/EnglishDxe/EnglishDxe.inf

  INF Binaries/haotian/QcomPkg/Drivers/UFSDxe/UFSDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/CmdDbDxe/CmdDbDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/PwrUtilsDxe/PwrUtilsDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/RpmhDxe/RpmhDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/NpaDxe/NpaDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/ULogDxe/ULogDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/MailboxDxe/MailboxDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/QcomScmiDxe/QcomScmiDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/VcsDxe/VcsDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/ClockDxe/ClockDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/SPMIDxe/SPMIDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/ICBDxe/ICBDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/SmemDxe/SmemDxe.inf
  INF MdeModulePkg/Universal/BdsDxe/BdsDxe.inf

  INF Binaries/haotian/QcomPkg/Drivers/RscDxe/RscDxe.inf

  INF EmbeddedPkg/SimpleTextInOutSerial/SimpleTextInOutSerial.inf
  INF MdeModulePkg/Universal/PrintDxe/PrintDxe.inf
  INF MdeModulePkg/Universal/Console/ConPlatformDxe/ConPlatformDxe.inf
  INF MdeModulePkg/Universal/Console/ConSplitterDxe/ConSplitterDxe.inf
  INF MdeModulePkg/Universal/Console/GraphicsConsoleDxe/GraphicsConsoleDxe.inf

!if $(USE_CUSTOM_DISPLAY_DRIVER) == 1
  INF Binaries/haotian/QcomPkg/Drivers/CPRDxe/CPRDxe.inf
!endif
  INF Binaries/haotian/QcomPkg/Drivers/SPIDxe/SPIDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/SdccDxe/SdccDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/FeatureEnablerDxe/FeatureEnablerDxe.inf

!if $(USE_CUSTOM_DISPLAY_DRIVER) == 1
  INF Binaries/haotian/QcomPkg/Drivers/DisplayDxe/DisplayDxe.inf
!else
  INF SiliciumPkg/Drivers/SimpleFbDxe/SimpleFbDxe.inf
!endif

  INF haotianPkg/Drivers/PmicKeysDxe/PmicKeysDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/ChargerExDxe/ChargerExDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/IPCCDxe/IPCCDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/OcdtDxe/OplusProject.inf
  INF Binaries/haotian/QcomPkg/Drivers/PmicGlinkDxe/PmicGlinkDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/QcomChargerDxe/QcomChargerDxeLA.inf
  INF Binaries/haotian/QcomPkg/Drivers/UsbPwrCtrlDxe/UsbPwrCtrlDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/TsensDxe/TsensDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/DDRInfoDxe/DDRInfoDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/UsbfnDwc3Dxe/UsbfnDwc3Dxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/XhciPciEmulationDxe/XhciPciEmulationDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/XhciDxe/XhciDxe.inf

  INF MdeModulePkg/Bus/Usb/UsbBusDxe/UsbBusDxe.inf
  INF MdeModulePkg/Bus/Usb/UsbKbDxe/UsbKbDxe.inf
  INF MdeModulePkg/Bus/Usb/UsbMassStorageDxe/UsbMassStorageDxe.inf

  INF Binaries/haotian/QcomPkg/Drivers/UsbMsdDxe/UsbMsdDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/UsbDeviceDxe/UsbDeviceDxe.inf

  INF Binaries/haotian/QcomPkg/Drivers/UsbConfigDxe/UsbConfigDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/UsbInitDxe/UsbInitDxe.inf

  # Drains the DualSerialPortLib ring out over a CDC-ACM gadget.
  #
  # Placement matters more than it looks.  The Qualcomm chain is
  #   UsbfnDwc3Dxe -> UsbDeviceDxe -> UsbConfigDxe -> UsbInitDxe
  # where UsbInitDxe is what actually calls UsbInitStartController (clocks, PHY, mode).
  # This driver only depexes on gEfiUsbDeviceProtocolGuid, which UsbDeviceDxe installs, so
  # sitting right after UsbDeviceDxe made it run BEFORE the controller was started -- Start()
  # then failed and the DWC3 was left claimed with nothing driving it, which is why the phone
  # dropped off USB entirely instead of enumerating.  Placing it after UsbInitDxe keeps the
  # whole chain ahead of it.
  INF haotianPkg/Drivers/UsbCdcAcmDxe/UsbCdcAcmDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/UCDxe/UCDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/RNGDxe/RngDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/PILDxe/PILDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/PILProxyDxe/PILProxyDxe.inf
  INF Binaries/haotian/QcomPkg/Drivers/SPSSDxe/SPSSDxe.inf

  #
  # Diagnostics: UEFI-side black box, writes \EFI\BOOT\haotian-uefi-*.txt on the
  # ESP.  Remove when not needed (see docs/uefi-fix.md §6.5).
  #
  INF haotianPkg/Drivers/UefiTraceDxe/UefiTraceDxe.inf
