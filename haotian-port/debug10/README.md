# debug10：USB 链可观测性探测

> 承接 `../debug8-9/README.md`。debug9 已把 USB 链从「`LocateProtocol` 就失败」推进到
> 「`Start()` 返回 Not Found」，但 `UsbfnDwc3Dxe` **静默失败、屏幕上没有任何报错行**，
> 这是当前最大的观测盲区。本轮只做一件事：**加一段无副作用的探测代码，把断点钉死**。

## 一、debug9 留下的三个可能

`UsbDeviceOpenProtocols: Failed to locate USB FN IO protocol: Not Found` 只说明
`gEfiUsbfnIoProtocolGuid`（`32D2963A-FE5D-4F30-B633-6E5DC55803CC`）不存在。
按设计它由 `UsbfnDwc3Dxe` 在 `UsbFnDriverBindingStart` 里安装，而该驱动是
UEFI_DRIVER 模型、靠绑定控制器句柄工作。屏幕无法区分以下三种情况：

| | 情况 | 含义 |
|---|---|---|
| **a** | `UsbInitDxe` 从未创建控制器句柄 | 没有东西可绑，后面全免谈 |
| **b** | 句柄存在，但没有任何 driver binding 认领它 | 绑定没被调度，或 `Supported()` 拒绝了它 |
| **c** | 有 binding 认领，但 `Start()` 失败、什么都没装 | `UsbfnDwc3Dxe` 内部失败（core base / platform config / SS PHY） |

debug9 屏幕**没有任何 `UsbfnDwc3Dxe` 报错行**，所以连 (b)/(c) 都分不开。

## 二、探测代码做了什么

写在 `haotianPkg/Drivers/UsbCdcAcmDxe/UsbCdcAcmDxe.c`，在 `UefiMain` 最开头、
`LocateProtocol` **之前**无条件执行。

**只读**：只查句柄数据库、只调 `Supported()`，**从不调 `Start()`**。
`Supported()` 按 UEFI 规范必须无副作用，所以这轮不会改变任何行为——
即使探测本身有 bug，最坏结果是屏幕多几行字。

### 1. 协议/句柄计数（`ProbeGuid`）

对每个 GUID 做 `LocateHandleBuffer(ByProtocol)`，打印状态和句柄数：

| 标签 | GUID | 为什么要查 |
|---|---|---|
| `USBFN-IO` | `32D2963A…` | `UsbDeviceDxe` 要找的就是它 |
| `USB-DEVICE` | `D9D9CE48…` | 本驱动要绑的协议 |
| `USBCFG` | `E722B03F…` | `UsbConfigDxe` 是否真的装出来了 |
| `PLATINFO` | `157A5C45…` | `UsbfnDwc3Dxe` 失败串里有 `Failed to get gEfiPlatformInfoProtocolGuid` |
| `MEMCARD` | `85C1F7D2…` | 失败串里有 `LocateHandleBuffer(gEfiMemCardInfoProtocolGuid) failed` |
| `CHIPINFO` | `B0760469…` | `UsbConfigDxe` 的 depex 依赖之一 |

后三项是**本轮新增的怀疑对象**：它们都在 `UsbfnDwc3Dxe.efi` 里出现过
（已用 GUID 扫描确认），如果缺任何一个，`UsbfnDwc3Dxe` 会在
`CreateUsbfnInstance` 阶段就失败，同样表现为「静默无输出」。

### 2. 控制器句柄定位（`DpHasVendor` + 主循环）

`UsbInitDxe` 的 `CreateDeviceInstance` 创建的句柄带一个 vendor device path 节点，
GUID 是 **`gUsbControllerInitGuid` = `1C0CFFCE-FC8D-4E44-8C78-9C9E5B530D36`**。

这个 GUID 的归属是本轮查证的：

- 声明在 `Silicon/Qualcomm/QcomPkg/QcomPkg.dec:18`，`[Guids]` 段
- **只出现在 `UsbConfigDxe.efi` 里**（`0x13048`），`UsbInitDxe.efi` / `UsbfnDwc3Dxe.efi` 都不含

探测遍历所有带 `gEfiDevicePathProtocolGuid` 的句柄，逐个走 device path 找这个
vendor 节点（同时接受 `HW_VENDOR_DP` 和 `MSG_VENDOR_DP` 两种类型），找到就打印：

```
haotian probe: ctrl <handle> usbfnio <status>
```

**`usb ctrl handles n=0` 就是情况 (a)**——`UsbInitDxe` 根本没建句柄。

device path 遍历是手写的，没引 `DevicePathLib`：FVMAIN 只剩不到 4 KiB，
为两次节点跳转拉进整个库不划算。

### 3. 绑定认领计数（`ProbeSupported`）

对每个控制器句柄，遍历所有 `gEfiDriverBindingProtocolGuid` 句柄，逐个调
`Supported()`，统计返回 `EFI_SUCCESS` 的个数：

```
haotian probe: bindings n=<总数>, claim ctrl=<认领数>
```

**这是 (b) 和 (c) 的判别器**：

| `claim ctrl` | 含义 |
|---|---|
| `0` | 没有任何驱动认领 → 绑定没被调度，或 `Supported()` 拒绝（情况 b） |
| `≥1` 且句柄上 `usbfnio` 是 `Not Found` | 有驱动愿意绑但从没 `Start()` → **没人调 `ConnectController()`**（情况 c 的一个变体，可修） |
| `≥1` 且 `usbfnio` 有值 | 协议其实在，只是 `UsbDeviceDxe` 找它的时机不对 |

## 三、构建结果

| 项 | 值 |
|---|---|
| 镜像 | `Mu-haotian-debug10.img` |
| SHA256 | `92a59f067009cce1e1154e5cd4c656b6334ecf8dabf40c0c8409a2e75dc4bf0d` |
| 大小 | 2,301,952 字节（与 debug8/9 相同） |
| 构建 | `Return Code 0x0`，`52 Images Verified`，`Success` |
| `UsbCdcAcmDxe` FV 占用 | `0x5A00` → `0x6000` |
| FVMAIN 剩余 | `0xBD0`（3024 B）→ **`0x5D0`（1488 B）** |

FV 仍有余量，但**已经不多**。如果下一轮还要加东西，`UefiTraceDxe`
（44 KiB，挂 `sda35`，而 haotian LUN0 只到 `sda34`，目前纯占位）是最优先该腾的。

探测字符串已确认进了镜像：

```
haotian probe: usb ctrl handles n=%u
haotian probe: %a %r n=%u
haotian probe: bindings n=%u, claim ctrl=%u
haotian probe: bindings %r
haotian probe: devpath handles %r
haotian probe: ctrl %p usbfnio %r
```

boot 结构与 debug8/9 一致：`header_version 4`、`page_size 4096`、`ramdisk = dummy`（5 字节）、
BootShim 112 字节、UEFI FD 3 MiB、DTB 949118 字节（SHA256 `6857392e…` 三版相同）。

## 四、上机观察点

刷 `Mu-haotian-debug10.img`（`fastboot boot`，不落盘）。**这轮不期待 COM 口出现**——
目的是拿信息，不是修问题。屏幕会多出若干行 `haotian probe:`。

按结果读：

| 屏幕现象 | 结论 | 下一步 |
|---|---|---|
| `usb ctrl handles n=0` | (a) `UsbInitDxe` 没建句柄 | 查 `UsbInitDxe` 的 `CreateDeviceInstance` / `UsbConfigStartController` |
| `PLATINFO` 或 `MEMCARD` 报 `Not Found` | `UsbfnDwc3Dxe` 在 `CreateUsbfnInstance` 就失败 | 补对应驱动的 depex（与 debug7/debug9 同类修法） |
| `USBFN-IO n=0` + `claim ctrl ≥1` | 绑定在但没人 `Start()` | **在 CDC-ACM 里对该句柄调 `ConnectController()`** —— 这可能是真正的修法 |
| `USBFN-IO n=0` + `claim ctrl 0` | `UsbfnDwc3Dxe` 没被调度或 `Supported()` 拒绝 | 查它的 depex 16 项是否全部可满足 |
| `USBFN-IO n≥1` | 协议在，只是时序问题 | 回到 `UsbDeviceDxe` 的 `UsbDeviceOpenProtocols` 时机 |

## 五、另一条并行线

debug9 截图已确认 **`Fat.efi` 成功挂载**（`Installed Fat Filesystem on D2309D98`），
说明 `DiskIo → Partition → UFS` 块设备链是通的。真正的 loader 交接断点是
`UFSDxe` 报 `Error getting gEfiKernelProtocolGuid handle, Status = 0xE`。

**这条线与 USB 无关，可以并行推进**，不必等 COM 口。

## 六、文件清单

| 文件 | 说明 |
|---|---|
| `Mu-haotian-debug10.img` | 探测版镜像 |
| `BUILD_REPORT-debug10.TXT` | 完整构建报告 |
| `SHA256SUMS` | 校验清单（已校验通过） |

回滚：VM 上 `/tmp/UsbCdcAcmDxe.pre-debug10/` 为改前源码；
`/tmp/Mu-haotian-debug8.img` 为基线镜像。

改动已同步到本地留档 `haotian-port/UsbCdcAcmDxe/`（`.c` 与 `.inf`），
VM 的 `~/haotian-stage/UsbCdcAcmDxe/` 与之一致，`fork-haotian.py` 重跑不会回退。
