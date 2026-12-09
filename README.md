# haotian iOS 26 移植项目（交接仓库）

在**小米 15 Pro（代号 haotian / 2410DPN6CC，SM8750 骁龙 8 Elite）**上引导 **iOS 26.6.2（23G90）** 的 XNU 内核与用户态。

本仓库是**交接仓库**：文档、自研驱动源码、构建与上机工具、各版镜像全在这里，目标是**换个人也能在一天内把链路跑起来**。
真正的代码树（UEFI、xnu、userland）不在这里，它们分别在虚拟机与 GitHub 上，见 [SETUP.md](SETUP.md)。

> 最后更新：2026-12-09 11:40 ｜ 当前进度与阻塞点见 **[STATUS.md](STATUS.md)**

---

## 一句话现状

**Apple 的 launchd 已经在 haotian 上成为 pid 1，并跑完了一串 boot task（usermanagerd、finish-restore、sysstatuscheck…）。
现在卡在苹果二进制的代码签名校验（4 KB 页哈希 vs 内核 16 KB 页）和 preboot 卷查找。**

这是一台**没有 Secure Enclave** 的高通手机，整条链路完全靠自建：

```
XBL/ABL（原厂）
  └─ fastboot boot Mu-haotian-xnu2.img
       ├─ BootShim          112 B，把自己搬到 UEFI FD
       ├─ UEFI（Mu-Silicium fork：haotianPkg）  屏幕 = FrameBufferSerialPortLib
       └─ XnuLoader         K90 轻量链，跳过菜单直启载荷；PSCI 复位可重试
            ├─ oem ramdisk 常驻区 11.29 GiB  → /dev/md0  = system26.apfs（iOS 26 用户态，243,890 文件）
            ├─ payload ramdisk 4 MiB         → /dev/md1  = root26.apfs（stage0 + 7 个目录，挂 /annibale）
            └─ XNU 内核 mach.development.bcm2837（xnu-12377.121.6，CI 云编译）
                 └─ BSD root: md0 → APFS → 我们的 init → **Apple launchd（pid 1）** → boot tasks
```

## 已打通 ／ 卡住

| 环节 | 状态 | 证据 |
|---|---|---|
| loader → UEFI → XnuLoader | ✅ | loader 日志 `CurrentEL=1`、`display 1440x3200 at fc800000` |
| 内核引导、多核、GIC、面板 | ✅ | `8 of 8 processors are running`、`MiniIOMobileFramebuffer: display 1125x2436`、背光 400 nits |
| 11 GB 常驻镜像 + APFS 挂根 | ✅ | `Added memory device md0`、`BSD root: md0`、`published volume disk1s1 (System)` |
| 用户态 → launchd 当 pid 1 | ✅ | launchd 完成 usermanagerd / finish-restore / sysstatuscheck 等 boot task |
| **Apple 二进制 exec 后存活** | ❌ **卡点 A** | 重签名后能 exec 并跑完点火序列，但约 1.5 s 后被杀：`Failed to verify codedirectory [-67062]` |
| **launchd 找 preboot 卷** | ❌ **卡点 B** | `failed to lookup preboot: 25` → `ignite() returned 25` |
| 触控 / 音频 / Wi-Fi / 相机 | ⬜ 未开始 | 第二阶段；触控是 Synaptics TCM-SPI，与 K90 的 goodix 不同 |

两条卡点的完整证据链、已排除的假设、下一步候选方案，全在 **[STATUS.md](STATUS.md)**。

## 接手第一天

1. **读三份文档**：本文件 → [STATUS.md](STATUS.md)（进度与卡点）→ [SETUP.md](SETUP.md)（环境与命令）。
2. **别急着刷机**：先看 `logs/` 里 12-07 ~ 12-09 的排障日志，那里记着**已经证伪的结论**，重走一遍至少浪费两天。
3. **复现一次最小链路**（约 30 分钟）：`fastboot boot D:/haotian-uefi/Mu-haotian-xnu2.img` → 确认屏幕出现 loader 菜单 →
   `tools/kernel-run.sh D:/haotian-uefi/mach.development.bcm2837 15 "-v"` → 看内核日志能否回到 `Waiting on ... IOMedia`。
4. **再跑一次内存路线**（约 40 分钟，依赖 D 盘已缓存的分块）：`tools/ramdisk-run.sh`。这一步能复现 launchd 起来。

## 仓库结构

| 路径 | 内容 |
|---|---|
| `README.md` / `STATUS.md` / `SETUP.md` | 交接四件套：索引、进度与卡点、环境与命令 |
| `REPRODUCE.md` / `MANIFEST.md` | **从零复刻的完整步骤**（含每步验收信号）与 release 资产清单/校验值 |
| `haotian-port/` | **主工作区**。13 份调研文档 + 自研驱动源码 + debug7~11 镜像与构建报告 |
| `haotian-port/*.md` | 硬件清单、内存图、面板时序、UFS/USB 调研、启动链、阶段二方案、内核构建 |
| `haotian-port/UefiTraceDxe/` `UsbCdcAcmDxe/` `DualSerialPortLib/` | 三个自研 UEFI 驱动/库（日志落盘、USB CDC-ACM、双通道串口） |
| `haotian-port/debug7` … `debug11/` | 各版镜像 + `BUILD_REPORT` + `SHA256SUMS` + 该版说明（**演进史在这里**） |
| `tools/` | 34 个脚本：镜像构建、内存图生成、APFS 修复、重签名、载荷打包、上机与取日志 |
| `logs/` | 12-07 / 12-08 / 12-09 三天完整排障记录 + 内核日志抓取样本 |
| `.github/workflows/` | `kernel.yml`（macOS runner 云编译 xnu-12377）、`userland.yml`、`build.yml` |
| `haotian.dtb` | 从手机取出的原生设备树（949,118 B），一切板级参数的源头 |
| `haotian-hw-inventory.md`、`haotian-iOS26-移植准备清单.md` | 整机普查与开工前清单 |

## 关键文档导读

| 想了解 | 看这里 |
|---|---|
| 为什么这么改、每个字段哪来的 | `haotian-port/uefi-haotian.md`（522 行，最全） |
| 内核怎么编、CI 怎么跑 | `haotian-port/kernel-build.md` + `.github/workflows/kernel.yml` |
| 启动链改了哪几处 | `haotian-port/xnu-boot-chain.md` |
| 根盘/用户态方案与风险 | `haotian-port/stage2-plan.md`（含"内存路线"章节） |
| UFS 与 USB 的坑 | `haotian-port/ufs-and-usb-findings.md` |
| 内存图 82 条怎么来的 | `haotian-port/uefi-memory-map.md` |
| 面板 221 包 init 序列 | `haotian-port/panel-init-sequence.md` |
| UniXNU 官方文档对照（我们为何不走它） | `haotian-port/unixnu-doc-findings.md` |

## 不在仓库里的东西（同样重要）

> 已经打进 **Release `v1.0-20261209`** 的：UEFI 镜像、内核、载荷、`root26.apfs`、编译好的用户态、
> `~/kxnu` 改动层、`~/k90top` 快照（共约 41 MB）。清单与 SHA256 见 [MANIFEST.md](MANIFEST.md)。
> **只有 10.3 GB 的 `system26.apfs` 进不了 release**（超过单文件 2 GiB 上限），按 [REPRODUCE.md](REPRODUCE.md) 从 IPSW 重建。

| 东西 | 在哪 | 丢了会怎样 |
|---|---|---|
| `Mu-haotian-*.img`（xnu2、debug7~11）、`mach.development.bcm2837` | `D:\haotian-uefi\` | 能从仓库脚本重建，但要 1~2 小时；xnu2 与内核建议另存一份 |
| 11 GB 常驻镜像 `system26.apfs` + 4 MB `root26.apfs` + `run-payload.bin` | `D:\haotian-uefi\`（分块在 `chunks/`） | **要重走 IPSW 下载（11.5 GB）+ 提取 + 合成，约半天** |
| iOS 26 提取后的 `ios26/` 目录（15 GB + 6 GB） | VM `~/ipsw/ios26/` | 同上；原始 `os.dmg`/`systemos.dmg` **已删**，必须重新下载 IPSW |
| UEFI 树 `~/udada`（uefi-dada + Mu-Silicium 子模块） | VM `192.168.20.62` | 可从 `tools/fork-haotian.py` 重建，需联网抓子模块（VM 连不上 github.com，用 API 绕） |
| xnu 树 `~/kxnu`（overlay，只含改过的文件） | VM `~/kxnu` | overlay 里的 `kern_minimac.c`、`miniamfi*` 是**唯一副本**，务必定期打包 |
| GitHub 仓库 `to-mid/haotian-kernel-ci` | GitHub（public） | 云编译 workflow 与产物 artifact 都在这里 |

## 明确作废的结论（别再重走）

这些是花了三天试出来的**负面知识**，写下来就是为了让接手的人不再试：

1. **USB CDC-ACM 串口这条路放弃。** `UsbfnDwc3Dxe` 是闭源二进制，外部依赖全部满足（debug10 实测 PLATINFO/MEMCARD/CHIPINFO 全 Success）却仍不装 `USBFN-IO` 协议，失败在内部、无法加日志。真正能用的日志通道是 debug11 的 **FAT 卷落盘** + loader 的 `fastboot oem log`。
2. **"UFS 认不到 LUN" 是错的。** `Fat.efi` 早已成功挂载（`Installed Fat filesystem on …`），OcdtDxe 的 `efi no media` 只是 CDT 分区不可见。loader 自带 Native UFS 驱动，`135 partitions and 6 units`。
3. **`gEfiKernelProtocolGuid` 不是 XNU 交接协议。** 它是 Qualcomm LK 调度器服务的封装，全树只有声明、无安装者，与 XNU 引导无关。
4. **UniXNU 启动链不是我们的目标。** 走 K90 轻量链（BootShim + XnuLoader）后，haotian 的三个痛点（无 ESP、FV 只剩 1488 B、闭源 USB 链死）全部绕开。UniXNU 仅作驱动参考。
5. **`strings -a` 搜不到新加的中文字符串** —— UEFI 里是 `CHAR16`，必须 `strings -a -e l`。曾据此误判"改动没编进镜像"。
6. **`oem ramdisk` 必须带 `begin`**：`oem ramdisk begin <total> <window>` 才是 streaming 协议；不带就落到一次性旧分支，11 GB 只剩第一块。
7. **`fastboot.exe` 单块不能超过 32 MiB**（主机内存不够，64/128/256 MiB 全部 `cannot load`）。

## 风险提示

- **这台机器的 userdata 没有备份**（478 GB，D 盘放不下）。目前走的是**内存路线、不划分区**，所以还没动过 `/data`；一旦进入第二阶段的分区步骤（`userdata-dual-carve.py`），失败即丢用户数据。动手前必须让用户自己决定并备份。
- **镜像里有苹果的系统文件**（用户态 15 GB 来自用户自有 IPSW），本仓库只放说明与校验，不放苹果二进制。
- 仓库为 **private**，且已脱敏（虚拟机密码、PAT 均不入库；`tools/vmssh.py` 改从 `VM_PASS` 环境变量读取）。release 资产同样扫描过 token / 私钥 / 密码 / 设备 MAC，见 `MANIFEST.md`。
- **本仓库不含任何苹果二进制**：系统镜像、dyld cache、IPSW 一律不入库，`haotian-port/` 下的 `.img` 是我们自己编的 UEFI 固件。
- 手机刷机不可逆的操作只有分区那一步；加载 loader 走 `fastboot boot`（不落盘），失败最多重启。
