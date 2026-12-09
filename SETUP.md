# 环境与复现

三台"机器"参与：**Windows 主机**（刷机 / 取日志）、**VMware 虚拟机**（构建、镜像合成）、**GitHub Actions**（内核与用户态云编译）。
手机不能直连 VM（VM 无 USB 直通），所以刷机一律在主机上做。

---

## 1. 主机（Windows，Git Bash）

```bash
export MSYS_NO_PATHCONV=1        # 用 vmssh.py 传远端路径时必加，否则 /tmp 会被改写成 Windows 路径

ADB="C:/Users/28130/Downloads/OPPOFirmwareTool-Windows-x64/tools/adb.exe"
FB="C:/Users/28130/Downloads/Xiaomi-QC解锁BL工具v2.5Plus/tools/fastboot.exe"

"$ADB" devices                    # 手机正常启动时是 192.168.103.210:5555（无线 adb，地址会变）
"$FB" devices -l                  # loader 阶段显示 xnuloader fastboot
```

主机上还放着整套产物：`D:\haotian-uefi\`（镜像、内核、11 GB 分块、klog 样本）。
**D 盘是唯一存储位，C 盘只剩 8.9 GB** —— 不要把大文件写 C 盘（曾把 C 盘写满到 0 字节）。

## 2. 虚拟机（构建用）

VMware `Ubuntu 64 位`，**192.168.20.62**，Ubuntu 26.04，12 vCPU / 9 GB，桥接到 `192.168.20.0/24`（主机 `192.168.20.20`）。
账号见 `logs/`，密码**不入库**（交接时单独给，`tools/vmssh.py` 从 `VM_PASS` 环境变量读，不设会直接报错退出）。

```bash
python tools/vmssh.py "uname -a"                       # 跑命令
python tools/vmssh.py --put ./tools/x.py /tmp/x.py     # 上传（务必先 export MSYS_NO_PATHCONV=1）
python tools/vmssh.py --get /tmp/x.py ./x.py           # 下载
echo "多行脚本" | python tools/vmssh.py -              # stdin 执行
```

VM 里要用的目录：

| 路径 | 内容 |
|---|---|
| `~/udada` | UEFI 树（`uefi-dada` + Mu-Silicium 子模块 + K90 `mu-silicium.patch` 已打） |
| `~/kxnu` | xnu overlay（**只含我们改过的文件**，是唯一副本：`files/bsd/kern/kern_minimac.c`、`files/libkern/amfi/miniamfi*.c`） |
| `~/userland` | K90 用户态树（`build.sh`、`compile_targets.py`） |
| `~/k90top` | `tools/k90auto`（`package.py`、`build-air.py`） |
| `~/ipsw/ios26` | 提取好的 iOS 26 目录（15 GB + 6 GB），`full-system.py check .` = CHECK_OK |
| `~/uefi-venv` | 装 lzfse 的 python（系统 python 被 PEP 668 拦） |

**注意**：VM 连不上 `github.com`，子模块走 `api.github.com` 读 SHA + `codeload` 取内容，发布资产走 API + `Accept: application/octet-stream`。SSH 15 分钟超时会杀远端长任务 → 用 `setsid` + 日志轮询。

## 3. 构建

### 3.1 UEFI 镜像（VM）
```bash
# 在 VM 的 ~/udada
mkdir -p Build                      # 必须先建，否则 build_uefi.py 会跑 --setup/--update 并因无 .git 失败
python tools/fork-haotian.py        # 幂等：生成 haotianPkg、打 depex、固化 UefiTraceDxe，16 项自检
python build_uefi.py -d haotian     # 产物 Mu-haotian.img
```
坑：`verify()` 只看 `extdep_state.yaml` 里的 version，但工具二进制必须真在；`GenericShellWrapper` 只找 `BaseTools/Source/C/bin/<cmd>`，不读 `EDK_TOOLS_BIN`。

### 3.2 内核（GitHub Actions，macOS runner）
`to-mid/haotian-kernel-ci` 仓库 → Actions → `kernel-xnu12377` → Run workflow。
- 只能 macOS：用户态/内核都要 Apple clang + iPhoneOS SDK；Linux 容器线只能编 xnu-8796（iOS 16.5），ABI 不匹配。
- 产物 `mach.development.bcm2837`（21,452,728 B，sha256 `290974c7…`），下载后放 `D:/haotian-uefi/`。
- 已知必改点：runner 没有 `nproc` → 需要 shim（`sysctl -n hw.ncpu`），否则 `-j` 参数为空直接失败。已在 workflow 里。
- 磁盘是主要风险：runner 约 14 GB，需求 20 GB+，workflow 里先删旧 Xcode / 模拟器 runtime。

### 3.3 用户态 + 根盘（CI + VM）
- CI：`userland.yml`（60 targets，`COMPILE_ONLY=1`）→ 产物 `obj/root`。注意 tar 顶层是 `ios26/`，要解到仓库根。
- 本地合成（VM）：`tools/make-images.sh`
  - `root26.apfs` 4 MB（134 files / 18 dirs）→ payload 的 `ramdisk=`，`/dev/md1`
  - `system26.apfs` 11,076,562,944 B（243,890 files / 245,759 dirs / 2,714 symlinks）→ `oem ramdisk` 常驻镜像，`/dev/md0`
  - 三个坑：`mkapfs.py` 的 `ProcessPoolExecutor()` 会卡死（用 `tools/patch-mkapfs-workers.py` 限并发）；assemble 峰值 20 GB 撑爆磁盘（用 `tools/patch-mkapfs-spool-release.py` 逐段 `PUNCH_HOLE` 释放，峰值降到 11 GB）；`pkill -f mkapfs` 会杀掉自己的 SSH shell，用 `[m]kapfs`。

## 4. 上机（主机）

### 4.1 只跑内核（30 分钟，最常用的冒烟测试）
```bash
"$FB" boot D:/haotian-uefi/Mu-haotian-xnu2.img          # 进 loader，屏幕出现菜单
tools/kernel-run.sh D:/haotian-uefi/mach.development.bcm2837 15 "-v cpus=8"
```
脚本做：`mkpayload` → `fastboot stage` → `oem run` → 等 `loader_return_after` 到点 → `oem log` + `get_staged` → 解析内核日志 PA/LEN → `oem stage` 取全量，落到 `D:/haotian-uefi/kernel-run.log`。
**预期到最后一行卡在** `Waiting on <dict>IOProviderClass IOMedia Content Apple_HFS`（无根盘，正常）。

### 4.2 跑完整用户态（内存路线，40 分钟 + 首次 6 分钟传输）
```bash
tools/ramdisk-run.sh
# 内部：oem ramdisk begin <total> <window>  →  331 × 32 MiB stage  →  stage run-payload.bin  →  oem run
```
- `total = 0x2956a0000`，`window = 0x2ce000000`（必须 32 MB 对齐、≤ 14 GB、`total ≤ window - 0x38000000`）。
- 分块缓存在 `D:/haotian-uefi/chunks/`，中断可续传。
- **刷完必须重启 loader 才能改窗口**（`oem ramdisk none` 只清 transfer 不清 `win_size`）。
- USB 链路偶尔失效（`Write to device failed (no link)`）→ **插拔数据线**重新枚举。

### 4.3 读日志
| 通道 | 怎么读 |
|---|---|
| loader 日志 | `fastboot oem log` + `fastboot get_staged out.log` |
| 内核完整日志 | `ramdisk-run.sh` 自动 `oem stage` 取全量（loader 的 log_buf 只有 32 KB，会截断） |
| UEFI 日志（debug11 起） | 挂载 FAT 卷读 `haotian-ring.txt` / `haotian-uefi-trace.txt` |
| 屏幕 | SEC/PEI 早期日志 loader 也能画在屏上 |

## 5. GitHub 相关（这台机器上的坑）

- 账号 `to-mid`，云编译仓库 `https://github.com/to-mid/haotian-kernel-ci`（public，macOS runner 免费；私有按 10× 计费）。
- **这台机器到 `github.com` 的带 body POST / 长轮询不通**（`git push`、device flow 都断），但 **`api.github.com` 稳定 200** → 上传文件、触发 workflow 一律用 contents/dispatches/runs API，不要依赖 `git push` 与 `gh auth login`。
- `gh` 是免安装版：`C:/Users/28130/tools/gh/bin/gh.exe`；用 `GH_TOKEN` 环境变量传 PAT（`gh auth login` 强制要 `read:org`，普通 PAT 会报 missing scope）。
- 代理：`192.168.100.107:1082` 可 curl 下载；`127.0.0.1:59092` 会 502。
- PAT 需要 `repo` + `workflow`。用完立刻去 https://github.com/settings/tokens 吊销。

## 6. 校验与自检

```bash
python tools/chk-bootimg.py <img>       # boot v4 头、page size、各段偏移
python tools/chk-memmap.py              # 内存图重叠检查
sha256sum -c haotian-port/debug11/SHA256SUMS
strings -a -e l <img> | grep haotian-   # 查 CHAR16 字符串，必须带 -e l
```

## 7. 排错心法

| 现象 | 先查 |
|---|---|
| 屏幕停住、loader 没菜单 | loader 是否真的跑起来（`fastboot devices`）、payload 是否 ≤ `PAYLOAD_CAP` |
| 内核日志缺尾部 | 用 `oem stage` 取全量，别信 `oem log` 的 32 KB |
| 改的字符串搜不到 | `strings -a -e l`（`CHAR16`），不是编码问题 |
| 镜像重建后行为回退 | 改动是否已固化进 `fork-haotian.py` 的 staged 列表（曾静默回退过一次） |
| `stage` 报 `cannot load` | 单块 > 32 MiB，主机内存不足 |
