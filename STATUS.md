# 当前状态与卡点（2026-12-09 11:40）

一句话：**launchd 已经是 pid 1 并跑完一串 boot task，剩下两个明确的阻塞点，都不是"能不能跑"的问题，是"苹果的签名与卷布局"问题。**

---

## 1. 进度时间线

| 日期 | 里程碑 | 关键产物 |
|---|---|---|
| **12-07** | 设备普查（root/分区/面板/触控/电源/Gunyah）、IPSW 提取、UEFI 移植（从 `dadaPkg` fork 出 `haotianPkg`）、内存图重算 | `Mu-haotian.img` 2,183,168 B、`MemoryMapLib.c` 80 条零重叠 |
| **12-08 上午** | debug7→debug11 五版迭代：USB 链定位 → depex 修复 → 可观测性探测 → **FAT 落盘日志通道打通** | debug11 SHA256 `cbe4e59f…` |
| **12-08 下午** | 弃 UniXNU 主线，改走 **K90 轻量链**（BootShim + XnuLoader）；平台识别 bug 修复 | `Mu-haotian-xnu1/xnu2.img` |
| **12-08 傍晚** | **XNU 首次上机成功**：8/8 核、GIC v3、面板点亮、Skywalk 自检全过 | 内核 `mach.development.bcm2837` 21,452,728 B |
| **12-08 夜间** | 用户态云编译（60 targets）、`system26.apfs`(11.08 GB) + `root26.apfs`(4 MB) 合成、11 GB 常驻镜像上机（`md0` 只认到 32 MiB，`oem ramdisk` 语法用错） | `run-payload.bin` 25,647,192 B |
| **12-09** | **修好 `begin` 语法后整链走通**：`BSD root: md0` → APFS → 我们的 init → **launchd 成 pid 1**；就地修 APFS 执行位；重写 Mach-O 签名页大小 | 见下 |

## 2. 12-09 修掉的三个问题（已闭环，不用再查）

### 2.1 rootfs 全部丢了执行位
- 提取器把 241,406 个文件都写成 `0664` → `stage0: cannot run /annibale/sbin/init: Permission denied` → iOS 主动关机。
- 内核 `load_init_program` 走特殊路径**不查执行位**，所以 `0644` 的 stage0 能跑，但 stage0 自己的 `execve()` 会查。
- 修法：`tools/apfs-fixmodes.py` **原地**改 APFS 镜像（不重建 11 GB）：走 catalog b-tree 逐条改 `j_inode_val_t.mode`（偏移 80，u16），统一 0755；重算节点 Fletcher-64（`fletcher64(block[8:])` 存前 8 字节）。改了 **259,134 个 inode / 53,469 个叶子节点**。
- Windows 坑：`os.open` 默认文本模式，读到 `0x1A` 当 EOF → 必须加 `os.O_BINARY`。旧分块备份在 `D:/haotian-uefi/chunks-old`。

### 2.2 `oem ramdisk` 必须带 `begin`
- 正确语法：`oem ramdisk begin <total> <window>`（streaming）。不带 `begin` 会落到旧的一次性分支，11 GB 只留第一块 32 MiB。
- 窗口一旦分配就不能改，**必须重启 loader**（`oem ramdisk none` 只清 transfer 不清 `win_size`）。

### 2.3 拿不到完整内核日志
- loader 的 `log_buf` 只有 32 KB，尾部会被截断。用 **`fastboot oem stage <PA> <LEN>`** 直接读内核内存窗口（日志里有 `kernel returned: log at <pa>, <len> bytes`）。
- `tools/ramdisk-run.sh` 已自动化：轮询 loader 回来 → `getvar result` → `oem log` + `get_staged` → 解析 PA/LEN → `oem stage` 取全量。

## 3. 卡点 A：Apple 二进制 exec 约 1.5 s 后被签名校验杀掉

```
Failed to verify codedirectory [-67062|errSecCSUnsigned]
```

**根因**：Apple 二进制的 CodeDirectory 用 **4 KB 页哈希**，而我们的内核是 **16 KB 页**（`PAGE_SIZE`/`PAGE_SHIFT` 差异导致验签时按 16 KB 切页，哈希自然对不上）。

**已做**：`tools/adhsign.py` 重写签名 —— 保留 ident/team/special slot/execSeg，只把 `pageSize` 改成 16384 并重算页哈希。
结果：**Apple 二进制能 exec 并完整运行**（`launchd_cache_loader` 跑完了整个 libignition 点火序列），但进程约 1.5 s 后仍被同一个错误杀掉。

**已排除**（每条都做过实验）：

| 假设 | 实验结果 |
|---|---|
| entitlements 问题 | `nSpecial=0` 也一样被杀 |
| 共享缓存签名问题 | dyld cache 的 CD 本来就是 `pageSize=16384`，但页哈希 0 处不匹配 |
| `pageSize` 本身选错 | 我们自己编的二进制用同样页大小完全正常 |
| 「因为是 pid 1 / 提前退出」 | 我们自己的 `hello_dyn` 作 pid 1 干净退出（`no exit reason available -- exit status 7`） |
| AMFI 策略拦截 | `amfi_get_out_of_my_way` / `amfi_allow_any_signature` / `cs_integrity_skip` 三个一起开也绕不过 —— 失败在**签名解析阶段**，不是策略阶段 |

**剩下的唯一差异**（下一步就从这里切）：
1. CD 的 **`execSegLimit`**：我们的 `0x8000`，Apple 的 `0x4000`。
2. **`nSpecial`** 与 special slot 的内容。
3. 重排 SuperBlob 时**不能**把 blob 补齐到 4 字节 —— entitlements blob 390→392 字节会让 special slot 5 的哈希对不上（已踩过）。
4. 内核侧验签代码 `kern_cs.c` **不在 overlay 里**（`~/kxnu` 只含我们改过的文件，如 `files/bsd/kern/kern_minimac.c`、`files/libkern/amfi/miniamfi*.c`）—— 要改内核验签逻辑必须走 CI（`kernel.yml`）或另取上游源码。

**候选实验（按性价比排序）**
1. 只改 Apple 二进制的 `execSegLimit` 为 `0x8000`（与我们一致），看 1.5 s 是否消失 —— 最小变量。
2. 用 `adhsign.py --drop` 逐个剔除 blob，确认是否某个 slot 触发二次校验。
3. 补一份**重签后的 dyld shared cache**（页哈希 0 处不匹配说明 cache 的 CD 与实际页不符），验证是否 cache 侧触发。
4. 最后才动内核：在 `kern_cs.c` 的 `cs_validate_page` / `codedir` 校验处打印失败的具体 slot 与 offset。

## 4. 卡点 B：launchd 找不到 preboot 卷

```
failed to lookup preboot: 25      →  ignite() returned 25
```

内存盘根里没有 preboot 卷，`launchd_cache_loader` 的 `ignite()` 直接失败。两条路：
1. **给 init 造一个 preboot 卷**（在 `root26.apfs` 里补 `/System/Volumes/Preboot`，或让 init 挂一个空 APFS 卷到该路径）。
2. **让 launchd 跳过这个 boot task**（挑一个不需要 preboot 的点火序列，或改 `launchd.plist` 依赖）。

## 5. 其它已知问题（不阻塞主线）

| 项 | 现象 | 判断 |
|---|---|---|
| AMFI 替代实现规则 | 无信任缓存，ad hoc 签名的二进制一律视作 platform binary，unsigned 的不是；launchd 发现系统守护进程不是 platform binary 就 panic | 与卡点 A 强相关，写在 `kern_minimac.c` 注释里 |
| 录屏 `rec_secs` | 取不到帧：内核显示驱动只记录走 swap 路径的帧，控制台文本不走 | 不影响，屏幕日志靠 loader 画 |
| 内核与 loader 争 USB | 内核接管 USB 后宿主无法与 loader 通信（`oem sh` 不可用） | 取日志一律走 `fastboot oem stage` |
| FV 空间 | FVMAIN 只剩 1488 B（`0x5D0`） | 再加模块要先腾：`XhciPciEmulationDxe`+`XhciDxe` 可省 ~131 KB |
| 触控 | Synaptics TCM over SPI，K90 是 goodix，驱动不能直接复用 | 第二阶段 |
| 音频 | WCD939X + CS35L43×2，与 K90 同组合 | 第二阶段可复用 |
| Wi-Fi | ath12k，对象已在 CI 编出（`NO_WIFI=0`） | 第二阶段接固件 |

## 6. 下一步建议（按顺序）

1. **攻卡点 A 的第 1 号实验**（改 `execSegLimit`），这是目前唯一"差异确定、变量最小"的方向。
2. 同时准备**卡点 B 的 preboot 卷**，两者互不依赖，可并行。
3. 卡点 A 若确认在签名解析，再把内核 `kern_cs.c` 的失败点打印做进 CI 编译（`kernel.yml` 换 ref 即可）。
4. 三个都过之后才进入第二阶段：分区（**不可逆，需用户确认和备份**）、触控、音频、Wi-Fi、Metal。

## 7. 交接时必须一起给的东西

- `D:\haotian-uefi\` 整个目录（镜像、内核、11 GB 分块、klog 样本）
- VM `192.168.20.62` 的 `~/kxnu`（唯一副本的 overlay 源码）、`~/udada`、`~/ipsw/ios26`、`~/userland`
- GitHub `to-mid/haotian-kernel-ci` 的仓库权限（云编译 workflow + 历史 artifact）
- 这台手机的**解锁状态不能丢**（`flash.locked=0`，刷回官方会锁）
