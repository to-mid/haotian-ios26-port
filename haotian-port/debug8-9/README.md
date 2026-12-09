# debug8 / debug9：UsbfnDwc3Dxe 依赖顺序修复

> 承接 `../debug7/README.md`。debug7 上机后拿到完整 DXE 早期屏幕日志，定位到 USB 日志通道的真实断点，
> 本轮拆成两个镜像以便失败时归因。

## 一、debug7 上机确认的根因

屏幕日志关键行（`Mu-haotian-debug7.img`，SHA256 `7b809810…`，`fastboot boot` 未落盘）：

```
UsbDeviceOpenProtocols: Failed
Start failed
locate USB FN IO protocol: Not Found
haotian CDC-ACM: (Not Found), log stays on panel only
nectsts:Attach,Data Role : UFP (DEVICE Mode),Lane : CC2,CoreNum:0
```

逐级确认：

| 环节 | 状态 |
|---|---|
| `UsbConfigDxe` depex 修复 | ✅ 生效（`UsbConfigDxe`/`UsbInitDxe`/`UsbDeviceDxe`/`UsbCdcAcmDxe` 屏幕均有 Loading 行） |
| 控制器模式 | ✅ 已在 DEVICE 模式（`UFP`、`CoreNum:0`、`CC2`） |
| `UsbDeviceDxe` 安装协议 | ❌ `UsbDeviceOpenProtocols()` 找不到 USB FN IO 协议 → `Start failed` |
| `UsbCdcAcmDxe` | ✅ 逻辑正确，`LocateProtocol` 失败后正常降级并打印 `log stays on panel only` |

**自写的 `UsbCdcAcmDxe` 没有问题**，断点在上游 `UsbDeviceDxe` 没能装出 `gEfiUsbDeviceProtocolGuid`。

### 已推翻的假设

- **XHCI host 抢占控制器** —— 不成立。屏幕 `Data Role : UFP (DEVICE Mode)` 证明控制器本就在 device 模式，
  之前基于 FV 加载顺序（`XhciPciEmulation`/`XhciDxe` 排在 device 栈之前）的推断作废。
  **不要拆 XHCI 主栈。**
- **屏幕看不到 DXE 早期行** —— 偏保守。实际能看到，此前的「观测死锁」已解除。

## 二、两个镜像的分工

| 镜像 | SHA256 | 相对 debug7 的改动 | 用途 |
|---|---|---|---|
| `Mu-haotian-debug8.img` | `29ec47e3…` | 无（仅用已固化脚本重建，作为基线） | 排除构建非确定性，确认基线可复现 |
| `Mu-haotian-debug9.img` | `2a4e84a2…` | `UsbfnDwc3Dxe.depex` 追加 `gQcomUsbConfigProtocolGuid` | 验证依赖顺序假设 |

## 三、debug9 的改动内容

`UsbfnDwc3Dxe` 是 UEFI_DRIVER 模型，靠 `UsbFnDriverBindingStart` 绑定并安装 USBFN 协议。
它的 depex 有 15 项但**不含 `gQcomUsbConfigProtocolGuid`（E722B03F）**，因此可能在
`UsbConfigDxe` 发布配置协议之前就尝试绑定，走 `Unable to open USB Config Protocol` 分支后什么都不装。

改动：给 `Binaries/haotian/QcomPkg/Drivers/UsbfnDwc3Dxe/UsbfnDwc3Dxe.depex` 末尾追加一个 PUSH：

```
270 → 288 字节，15 → 16 个 GUID
PUSH E722B03F-B250-42CE-8EBD-5BD51812D037   ← 新增（gQcomUsbConfigProtocolGuid）
```

用依赖而非文件顺序把它压到 `UsbConfigDxe` 之后。这与 ios-party 的 HK3
（「拿到 USB Init + DWC3 binding，`StartController` 成功但 USB Function IO 仍 Not Found」）高度吻合。

已固化进 `tools/fork-haotian.py`（`patch_usbfn_dwc3_depex`），重跑不会回退。
该函数幂等，且遇到未知 depex 布局会直接报错而非静默改写。

## 四、构建验证

| 项 | debug8 | debug9 |
|---|---|---|
| 构建结果 | `Return Code 0x0` | `Return Code 0x0` |
| Images Verified | 52 | 52 |
| 模块数 | 53 | 53 |
| FVMAIN Occupied | `0x851420` | `0x851430` |
| FVMAIN Free | `0xBE0` (3040 B) | `0xBD0` (3024 B) |
| FV 内 `UsbfnDwc3Dxe` dpx | 270 B / 15 GUID | 292 B / 16 GUID（含 E722B03F） |

FVMAIN 仅少 16 字节（新增依赖），无空间风险。

两个镜像 boot 结构一致：`header_version 4`、`page_size 4096`、`ramdisk = dummy`（5 字节占位）、
BootShim 112 字节、UEFI FD 3 MiB、DTB 949118 字节（SHA256 `6857392e…` 两版相同）。
仅 UEFI FD 哈希不同，符合预期。

## 五、上机观察点

刷 `Mu-haotian-debug9.img`（`fastboot boot`，不落盘），重点看：

| 屏幕/主机现象 | 含义 | 下一步 |
|---|---|---|
| `haotian CDC-ACM: gadget up, VID … PID …` | ✅ 修复成功 | 用 115200 8N1 打开 COM 口抓完整日志，转攻 UFS |
| Windows 出现 `haotian UEFI Log` COM 口 | ✅ gadget 已枚举 | 同上 |
| 仍是 `locate USB FN IO protocol: Not Found` | ❌ 依赖顺序不是根因 | 排查 SoC 匹配性（见下） |
| 出现 `UsbFnDriverBindingStart: …` 新报错 | 前进了一步 | 按具体错误继续 |

**若 debug9 仍失败**，下一个要排除的是 SoC 匹配性：预编译驱动的构建路径为
`8120` / `PakalaLAA`，而本机是 **SM8750 / SUN / soc_id=618**。若 `UsbfnDwc3Dxe`
是为别的 SoC 编的，寄存器基址或核心数可能不匹配，加 depex 也救不回来。

## 六、文件清单

| 文件 | 说明 |
|---|---|
| `Mu-haotian-debug8.img` | 基线镜像（无 depex 改动） |
| `Mu-haotian-debug9.img` | 追加 QcomUsbConfig 依赖后的镜像 |
| `BUILD_REPORT-debug9.TXT` | debug9 完整构建报告 |
| `SHA256SUMS` | 本目录校验清单 |

回滚：VM 上 `~/fork-haotian.py.pre-debug9-1025` 为改 depex 前的脚本；
`/tmp/Mu-haotian-debug8.img` 为 debug8 镜像。
