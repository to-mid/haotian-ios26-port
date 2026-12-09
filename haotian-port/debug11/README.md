# debug11 — 日志落盘（不依赖 USB）

**SHA256** `cbe4e59f3dadab79e465e105cf4ef6c2049aa15afb7f6fda5c8f42f9b3bd825d`
2,301,952 字节，构建 `Return Code 0x0` / `0052 Images Verified` / `PROGRESS - Success`。
FVMAIN 剩余 `0x5D0`（1488 字节，与 debug10 相同）。

> 首次构建得到 `186b562c85a373c51c83e7e46c368966e1c6572fb7143cf58dac9c92200d1c8e`，
> 固化进 `fork-haotian.py` 后完整重建得到上面的 `cbe4e59f…`。两者功能输入一致，
> 差异来自 GenFds/gzip 打包层的非确定性（debug7 已记录同一现象）。
> **以 `SHA256SUMS` 中的 `cbe4e59f…` 为准**，该镜像由脚本完整复现。

## 为什么做这一版

debug10 的探测结果推翻了原先的假设（实机日志）：

```
haotian probe: USBFN-IO Not Found n=0
haotian probe: USB-DEVICE Success n=1
haotian probe: USBCFG Success n=1     ← debug9 的 depex 修复生效
haotian probe: PLATINFO Success n=1   ← 推翻"缺 PLATINFO"
haotian probe: MEMCARD Success n=7    ← 推翻"缺 MEMCARD"
haotian probe: CHIPINFO Success n=1
```

`UsbfnDwc3Dxe` 的外部依赖全部满足，却仍不安装 USBFN-IO —— 失败在闭源驱动内部，
无法加日志。**串口不是改几行能解决的**，因此改为先打通一条不依赖 USB 的日志通道。

## 根因：写盘代码可用，但永不触发

`UefiTraceDxe` 早已具备完整 FAT 写盘能力，但 `FindEspRoot()` 要求卷上存在 ESP 标记文件：

```c
Status = Volume->Open (Volume, &Probe, mEspMarkers[Marker], EFI_FILE_MODE_READ, 0);
if (!EFI_ERROR (Status)) {   // 必须命中标记才认这个卷
  ...
  return EFI_SUCCESS;
}
```

haotian LUN0 只到 `sda34`，没有 ESP，标记文件不存在 → 三个写盘函数全部静默返回
`EFI_NOT_FOUND`。而日志已证明 FAT 栈正常：`Installed Fat filesystem on D2308 98`。

## 改动（`UefiTraceDxe.c`，本地留档 `haotian-port/UefiTraceDxe/`）

1. **`FindEspRoot()` 增加 fallback**：pass 1 仍优先找带 ESP 标记的卷；pass 2 退到
   第一个能通过**写探测**的 FAT 卷。探测用 `\haotian-probe.tmp` 创建后立即删除 ——
   `OpenVolume` 成功不足以证明可写，只读卷要到写文件时才暴露。
2. **新增 `WriteRingFile()`**：把 `DualSerialPortLib` 的 `Log_Ring`（`0xA3900000`，256 KiB）
   整段落盘为 `\haotian-ring.txt`。控制字节折叠为 `.`，保留 CR/LF/TAB 与行结构。
   这是最有价值的文件：ring 从 SEC 起累积，含屏幕滚过、且 USB gadget 永远带不走的
   SEC/PEI 早期输出。
3. **心跳与 EBS 都调用 `WriteRingFile()`**：ring 持续增长，每次 tick 重新覆盖写，
   保证留下的是最后一次。
4. **路径从 `\EFI\BOOT\` 改为卷根目录**：FAT 的 `Open()` 不创建中间目录，
   无 ESP 的卷上 `\EFI\BOOT\` 不存在，写入必然失败。

## 产物

| 文件 | 内容 |
|---|---|
| `\haotian-ring.txt` | Log_Ring 全量（SEC 起全部 DEBUG 输出） |
| `\haotian-uefi-trace.txt` | 心跳 / stage / boot option / GOP / 已加载镜像 |
| `\haotian-uefi-memmap.txt` | 完整 EFI 内存图 |
| `\haotian-imem.txt` | 上次内核崩溃的 IMEM 记录 |

已验证四个路径串与 `\haotian-probe.tmp` 均以 UTF-16LE 进入镜像。

## 固化

`UefiTraceDxe` 此前**不在** `fork-haotian.py` 的 staged 源列表里，重建会静默回退到
无 fallback 的上游版本。现已加入 `("UefiTraceDxe", "Drivers")`，并新增 3 项自检：

```
OK  UefiTrace FAT fallback     (haotian-probe.tmp)
OK  UefiTrace ring dump        (haotian-ring.txt + HAOTIAN_LOG_RING_MAGIC)
OK  UefiTrace root paths       (无 \EFI\BOOT\haotian 前缀)
```

自检共 16 项全 OK，且重跑脚本 + 完整重建后 ring 字符串仍在镜像内。

## 上机后怎么读

刷入后**不需要等 COM 口**，直接挂载那个 FAT 卷：

```bash
adb shell su -c 'mount -t vfat -o rw /dev/block/sdaN /mnt/haotianlog'
adb shell cat /mnt/haotianlog/haotian-ring.txt
```

`N` 需按实际 FAT 分区号确定（先 `ls /dev/block/sd*` 逐个试，或看 `dmesg | grep -i fat`）。

若文件**完全没出现**，则说明该 FAT 卷只读或无可写卷 —— 那时屏幕日志仍是唯一渠道。

## 这版不期待什么

- **不期待 COM 口出现**：USB 链断点未变（`UsbfnDwc3Dxe` 内部），本版未碰它。
- `OplusProject` 仍报 `start failed: Unsupported`（CDT 分区不可见）。
- `SPSSLib_LoadSPSS` 仍 `Load Error`；SCMI `Protocolid 0x13` 持续 `error = -2`。

## 与 XNU 交接线的关系

落盘与 USB 无关，可并行推进。已知交接断点仍是 `UFSDxe` 找不到 `gEfiKernelProtocolGuid`
（`Status = 0xE`）。**拿到 ring 全文后，UFS 那 6 条致命路径**（HWIO locate /
`UFS_MEM_UFS` map / `UFS_MEM_ICE` map / IOMMU attach / Shared IMEM / PHY init）
才能逐条区分 —— 这正是本版的目的。
