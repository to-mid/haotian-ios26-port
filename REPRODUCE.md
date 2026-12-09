# 从零复刻（REPRODUCE）

目标：拿到本仓库 + 一个 release 包，在一台全新的机器上把"launchd 成为 pid 1"这条链路重新跑出来。

预计：**新机器到首次点亮 6~8 小时**（其中 2 小时是下 11.5 GB IPSW，其余是编译与传输）。
磁盘：主机 D 盘 **40 GB 空余**（11.5 GB IPSW + 10.3 GB 系统盘 + 分块缓存），VM **60 GB**。

---

## 0. 前置条件

| 项 | 要求 |
|---|---|
| 手机 | 小米 15 Pro（`2410DPN6CC` / haotian），**Bootloader 已解锁**（`flash.locked=0`），有 root（KernelSU 即可，只读信息用） |
| 主机 | Windows + Git Bash，能跑 `adb` / `fastboot`（`fastboot boot` 不落盘，风险低） |
| 虚拟机 | Ubuntu 24.04+，12 vCPU / 9 GB 起，**60 GB 磁盘**，能 `apt install ipsw` 依赖 |
| GitHub | 有 macOS runner 的额度（public 仓库免费；private 按 10× 计费，本仓库已改 private） |
| 网络 | 能下 `updates.cdn-apple.com`；VM 若连不上 `github.com`，按 `SETUP.md` §5 走 API 绕 |

**绝对不能做**：`fastboot flash` 任何分区、进入第二阶段的分区改写（`userdata-dual-carve.py`）。本流程全程内存态。

## 1. 取 IPSW 并解密（VM，约 2 小时）

```bash
# 目标：iPhone18,3 (iPhone 17 / V57AP) iOS 26.6.2 23G90
# 11,481,186,987 B
# sha256 df5557bbfb2461e77b85dc7bef660af40e431d27e9750087850852d6890e8a3a
tools/fetch-ipsw.sh                 # 在 VM 里跑；失败就手动下再传 --put
```

iOS 26 的 `OS` / `Cryptex1,SystemOS` 是 **AEA 加密 dmg**，7z 解不开，`hdiutil` 也没用：

```bash
ipsw extract --dmg fs  <ipsw> -o out/      # OS
ipsw extract --dmg sys <ipsw> -o out/      # SystemOS
ipsw extract --dmg app <ipsw> -o out/      # AppOS（明文）
ipsw fw aea -k file.dmg.aea                # → base64 密钥（按文件独立，非通用）
ipsw fw aea -b <base64> file.dmg.aea -o out/
```

预期尺寸（与 K90 文档逐字节一致）：`094-96558-090.dmg` 9,758,048,256 / `094-95851-092.dmg` 5,261,754,368 /
`094-96441-094.dmg` 14,680,064 / `094-95494-093.dmg` 180,355,072。
对不上说明取错了版本，别往下走。

## 2. 提取 APFS 卷（VM）

```bash
tools/extract-ios26.py              # → ~/ipsw/ios26（system 15 GB + app 6 GB）
# 关键：decmpfs type 14 = LZBITMAP，K90 的 reader 只认 zlib/raw/lzfse
gcc -shared -fPIC -O2 tools/lzbitmap.c -o ~/liblzbitmap.so   # 提取器 ctypes 调它
python tools/diag-apfs.py ~/ipsw/ios26/system    # 自检
```

**坑**：LZBITMAP 的 scratch 必须 `0x4000`（token 输入从 `0x2000` 起、RLE 输出 `0..0x1FFF`），
按 apfs-fuse 的 `0x1000` 截断会误杀（错误 1597 → 268 → 0）。
**坑**：提取器会把文件写成 `0664`，第 4 步必须补执行位。

## 3. 用户态（二选一）

- **省事**：直接用 release 里的 `userland-obj-root/`（`obj/` + `root/`），跳到第 4 步。
- **自建**：GitHub Actions 跑 `.github/workflows/userland.yml`（60 targets，`COMPILE_ONLY=1`，约 25 分钟），
  产物 tar 顶层是 `ios26/`，**要解到仓库根**而不是子目录。

## 4. 合成两个 APFS 盘（VM，约 40 分钟）

```bash
tools/make-images.sh                # → root26.apfs (4 MB) + system26.apfs (10.3 GiB)
```

必须打的两个补丁（脚本里已含）：

| 补丁 | 不打会怎样 |
|---|---|
| `patch-mkapfs-workers.py` | `ProcessPoolExecutor()` 直接卡死 |
| `patch-mkapfs-spool-release.py` | assemble 峰值 20 GB，磁盘撑爆（打完峰值 11 GB） |

**然后必须补执行位**（否则 `stage0: cannot run /annibale/sbin/init: Permission denied` → iOS 主动关机）：

```bash
python tools/apfs-fixmodes.py --apply D:/haotian-uefi/system26.apfs
# 预期：259,134 个 inode、53,469 个叶子节点被改写；原地改，不重建 11 GB
python tools/apfs-fixmodes.py --show /annibale/sbin/init    # 应为 0755
```

原理：内核 `load_init_program` 走特殊路径不查执行位（所以 0644 的 stage0 能跑），但 stage0 自己的 `execve()` 会查。

## 5. UEFI 固件（VM）

```bash
cd ~/udada && mkdir -p Build
python <repo>/tools/fork-haotian.py     # 从 dadaPkg fork 出 haotianPkg，16 项自检必须全 OK
python build_uefi.py -d haotian         # → Mu-haotian.img（≈2.2 MB）
```

**坑**：必须先 `mkdir Build`，否则 `build_uefi.py` 会跑 `--setup/--update`，而这棵树没 `.git`、VM 也连不上 github.com。
**坑**：`GenericShellWrapper` 只找 `BaseTools/Source/C/bin/<cmd>`，不读 `EDK_TOOLS_BIN`。
**自查**：`strings -a -e l Mu-haotian.img | grep haotian-` —— 宽字符串必须带 `-e l`，否则会误判"改动没编进去"。

## 6. 内核（GitHub Actions）

Actions → `kernel-xnu12377` → Run workflow（`ref=k90-port`，`wifi=no` 更快）。
产物 `mach.development.bcm2837`，21,452,728 B，sha256 `290974c7…`。
第一阶段的要点是**不改内核源码**，因此这一步本质是验证 CI 与工具链。

## 7. 打载荷（主机）

```bash
python tools/mkpayload.py --kernel mach.development.bcm2837 \
       --ramdisk root26.apfs --out run-payload.bin
# 上限 PAYLOAD_CAP=0x03700000（55 MiB）；超了先看 haotian-port/debug11/README.md 的 FV 余量一节
```

## 8. 上机

```bash
export FB=".../fastboot.exe"; ADB=".../adb.exe"
"$FB" boot D:/haotian-uefi/Mu-haotian-xnu2.img          # 进 loader
tools/kernel-run.sh D:/haotian-uefi/mach.development.bcm2837 15 "-v cpus=8"   # 仅内核冒烟
tools/ramdisk-run.sh                                     # 完整内存路线（首次 6 分钟传输 + 40 分钟）
```

`ramdisk-run.sh` 的协议要点：`oem ramdisk begin <total> <window>`（**必须带 begin**），
`total=0x2956a0000`、`window=0x2ce000000`（32 MB 对齐、≤14 GB、`total ≤ window - 0x38000000`），
单块 `stage` 不能超过 32 MiB（fastboot 会 `cannot load`）。窗口一旦分配，**必须重启 loader** 才能改。

## 9. 每步的验收信号

| 阶段 | 看到什么算成功 |
|---|---|
| 第 1 步 | 四个 dmg 尺寸逐字节匹配 |
| 第 2 步 | `~/ipsw/ios26` 下 system 约 15 GB、`full-system.py check .` = CHECK_OK |
| 第 4 步 | `apfs-fixmodes.py --show` 显示 `0755` |
| 第 5 步 | `fork-haotian.py` 打印 `16 项自检全 OK` |
| 第 6 步 | `0052 Images Verified` / `PROGRESS - Success` |
| 第 8 步（内核） | `8 of 8 processors are running`，末行停在等 IOMedia（正常） |
| 第 8 步（内存路线） | `BSD root: md0` → `launchd` 成 pid 1 → `usermanagerd` 等 boot task |

**到了最后一行，你就复刻到了 2026-12-09 的状态**——再往后就是 `STATUS.md` 里的两个卡点。

## 10. 常见失败对照

| 现象 | 原因 | 处理 |
|---|---|---|
| `stage0: cannot run .../init: Permission denied` 然后关机 | 没补执行位 | 第 4 步的 `apfs-fixmodes.py` |
| `md0` 只有 32 MiB | `oem ramdisk` 少了 `begin` | 重启 loader 重来 |
| `Write to device failed (no link)` | USB 链路失效 | 插拔数据线重新枚举 |
| 内核日志尾部缺失 | loader `log_buf` 只有 32 KB | 用 `fastboot oem stage <PA> <LEN>` 读全量 |
| 重建后行为回退 | 改动没固化进 `fork-haotian.py` 的 staged 列表 | 看 `debug11/README.md` 的"固化"一节 |
| `Failed to verify codedirectory [-67062]` | 这是**已知卡点 A**，不是复刻失败 | 见 `STATUS.md` §3 |
