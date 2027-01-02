# 查看 iOS 26 移植进展

会话 `01a26006-ccae-7391-a7e4-66650a82b0bd`。仅包含用户消息和助手可见回复；时间为 UTC。凭据及个人标识已脱敏。

## 2026-12-10T12:56:31.088Z · user

[https://github.com/to-mid/haotian-ios26-port](https://github.com/to-mid/haotian-ios26-port)，看看这个项目，项目在另一台机器上跑的，现在本地的空间不大，注意使用，编译在192.168.20.62 tomid 机器上编译的，需要的话可以用GitHub云服务器编译，现在看看进展到那一步？

## 2026-12-10T12:56:36.632Z · assistant

我先查看仓库里的说明、最近提交和构建记录，确认目前进展；本地只做轻量检查，不下载大型依赖或编译。

## 2026-12-10T12:57:34.626Z · assistant

远程机器的 SSH 服务可以连通。本地还没有项目副本，我会直接读取远端的代码状态和构建日志，同时核对 GitHub 上的提交与构建结果。

## 2026-12-10T12:58:54.735Z · assistant

已确认启动链到了 Apple `launchd`（PID 1），但还没有进入可用的 iOS 桌面。文档里有一处关键更新：README 仍把卡点归因于 4 KB/16 KB 页大小，而较新的 STATUS 已排除它是当前验签失败的原因，重点转向分离签名和 Preboot／服务缓存。我再核对今天新增的 GPU、DSU 工具是否已有实机成功记录。

## 2026-12-10T12:59:43.909Z · assistant

目前到了 **“内核已启动，Apple 的 launchd 已运行，但还没进入可用的 iOS 桌面”** 这一步。我核对了 GitHub 提交、启动日志，并登录 `[LAN_IP] / tomid` 检查了产物。

| 环节 | 当前进展 |
|---|---|
| UEFI → XnuLoader → XNU | 已打通，记录显示 8 核运行、屏幕点亮 |
| 系统镜像与 APFS | 已完成，能够从内存盘挂载系统根目录 |
| Apple 用户态 | launchd 已成为 PID 1，执行多项启动任务 |
| 正常启动至桌面 | 尚未完成 |
| 触控、音频、Wi-Fi 等 | 尚无本机适配完成的证据 |

**当前主要卡在两个地方：**

- **签名校验**：`launchd_cache_loader` 校验 `launchd.plist` 的分离签名时返回 `-67062 / errSecCSUnsigned`，随后触发 panic。
- **Preboot／服务缓存**：Preboot 查询返回 `25 / ENOTTY`；按项目对照实验，跳过缓存加载器又会因 `No service cache` 退出。

这里要注意：**README 的“4 KB／16 KB 页大小导致当前验签失败”已被较新的 [STATUS.md](https://github.com/to-mid/haotian-ios26-port/blob/main/STATUS.md) 修正**，后续应按 STATUS 排查。

最新提交是 **2026 年 12 月 10 日 11:27（北京时间）**，新增 GPU 首轮测试、DSU 加载和日志回收脚本，以及上游方案调研。它说明测试工具在推进，**还不能证明 GPU 已跑通或桌面已启动**。

编译环境也确认了：

- 远端保留着源码树、约 **11.08 GB 的系统镜像**和 **4 MB 辅助镜像**；检查时没有发现正在运行的编译任务，磁盘约剩 **14 GB**。
- GitHub 云编译已有成功记录：[内核](https://github.com/to-mid/haotian-kernel-ci/actions/runs/48024575887)、[用户态](https://github.com/to-mid/haotian-kernel-ci/actions/runs/48041559381)，均在 12 月 8 日完成。

建议下一步先补强运行期间的日志回收，再解决签名和真实 Preboot／服务缓存这两关。本次仅做只读检查，本地只保存了少量文档，没有拉取完整仓库、下载大型镜像或启动编译。

## 2026-12-10T13:02:35.037Z · user

[DEVICE_SERIAL]。adb已经连上了，当前正常安卓。我想说，能不能通过dsu进，而不是每次都把镜像加载到内存？然后现在进去loader后一直白苹果，怎么办？

## 2026-12-10T13:02:41.340Z · assistant

我先检查 `[DEVICE_SERIAL]` 的连接状态、现有 DSU 配置，以及 loader 对 DSU 按需读取的支持情况；再结合启动日志判断白苹果停在哪一层。

## 2026-12-10T13:04:15.421Z · assistant

手机已确认：DSU 显示“已安装、未启用”，当前 Android 正常。源码也确认了：这版 `oem dsu load` 仍会把系统镜像整盘读进 RAM，只是省掉了 USB 上传。要做到按需从 DSU 读取，还缺 DSU 块设备映射和对应的启动入口。

白苹果本身无法判断是停在 loader、内核还是用户态。我正在核对现有启动入口和日志通道，先保留当前 Android 状态。

## 2026-12-10T13:05:20.191Z · assistant

**可以走 DSU 按需读取，但目前这版还没接通这条路线。** 我已检查 `[DEVICE_SERIAL]`：手机正常运行 Android，DSU 状态是 **已安装、未启用**。

两种方式的区别是：

| 方式 | 启动时的行为 |
|---|---|
| 现有 `oem dsu load` | 从手机存储把约 11 GB 系统镜像整盘读进 RAM，省掉 USB 上传 |
| 你想要的按需读取 | 镜像留在 DSU，内核需要哪个块才读取哪个块 |

源码里已有 UFS 块服务基础，但还缺 **DSU 镜像到块设备的映射，以及从小启动盘挂载 DSU 系统的入口**。所以仅增加 `ufs=2` 参数还不够。项目的[上游方案对照](https://github.com/to-mid/haotian-ios26-port/blob/main/haotian-port/upstream-flows.md)记录了这条实现路线。

**白苹果有一个关键发现：loader 自己就会画苹果标志。** 菜单选择 iOS 后会先显示它，再判断有没有可启动的 payload。因此，看到白苹果不能证明已经进入 iOS：

- **只启动 loader 就白苹果**：可能仍在等待 payload／启动命令。
- **执行 `oem run` 后白苹果**：需要取该轮日志，判断是否卡在内核、显示初始化，或之前的签名／服务缓存问题。

现在不用重装 DSU，也不要在 Android 的 DSU 通知中直接启用；那不会自动补齐 XNU 启动链。下一步应先确认你白苹果出现在哪个阶段，再抓对应日志。**更换镜像读取方式本身，不能解决已有的用户态启动卡点。**

本次没有重启手机、修改分区或加载大型镜像。

## 2026-12-10T13:06:54.153Z · user

已经有root了，你可以提取你需要的信息

## 2026-12-10T13:07:00.852Z · assistant

我先重新检查 root 权限，读取 DSU 的实际布局、启动配置和保留下来的日志，确认现有镜像能否直接用于按需读取。

## 2026-12-10T13:08:46.725Z · user

继续

## 2026-12-10T13:08:53.012Z · assistant

我继续检查目标手机的连接和 root 状态；连接恢复后，只提取 DSU 元数据、启动信息和相关日志。

## 2026-12-10T13:09:53.991Z · assistant

root 已确认可用。手机里确实保留着一个 16 GiB 的 DSU 系统镜像槽，另有 2 GiB 数据槽；但“已安装”还不能证明里面是完整有效的 APFS 镜像。我正在解析块映射并检查实际数据。

另一个发现是：`boot_a` 的前 4 KiB 全为零，当前 Android 从 B 槽启动。这说明至少不能把 A 槽当成已经验证可启动的 loader；我会继续检查，不切换槽位。

## 2026-12-10T13:14:14.187Z · assistant

DSU 的实际数据已验证：原始存储中能读到有效 APFS，抽查的 58 个元数据块校验全部通过；系统卷约 11.08 GB，分散在 1089 段存储区域里，不能当成一整段连续分区读取。

里面的 `launchd.plist` 已存在且权限正确，`launchd_cache_loader` 也不是“入口直接返回成功”的实验版本。不过容器仍只有 System 卷，没有真实 Preboot 卷。手机的 pstore 目前为空，尚未找到这次白苹果的崩溃日志，因此还不能确定它停在哪一步。

## 2026-12-10T13:15:25.607Z · assistant

发现一个比旧文档更具体的疑点：手机 DSU 内的 `launchd.plist` 与分离签名逐页匹配，两套哈希均为 557/557 通过；但远端现有辅助盘带着另一份 plist，且没有对应签名。手机里的 stage0 逻辑会用辅助盘的 XPC 目录覆盖系统目录。

如果白苹果那轮使用的正是这份辅助盘，这个覆盖就可能解释验签失败。还需核对实际启动 payload，才能把它定为本轮根因。

## 2026-12-10T13:16:00.814Z · assistant

root 已可用，信息提取完成，有一个新的关键发现：

- **DSU 镜像有效**：已读到 APFS，元数据抽查全部通过，无需重装。
- **系统里的 plist 与签名匹配**：两套页哈希均为 557/557 通过。
- **辅助盘可能覆盖了正确文件**：远端 `root26.apfs` 带着另一份 plist，却没有对应签名；stage0 会将这个目录覆盖到系统路径。**若上次使用的是这份辅助盘，它可能就是验签失败的重要原因。**
- **按需读取尚未接通**：现有 loader 仍将 DSU 整盘复制进 RAM，需要补齐块映射和启动入口。
- pstore 为空，暂未取得白苹果那轮的日志，不能确认本轮根因。

下一步优先核对实际启动 payload 的辅助盘，验证 XPC 覆盖问题。

[完整检查记录](outputs/DSU与白苹果只读检查.md)。本地仅保存约 **3.65 MB**，没有重启、切槽或刷写手机。

## 2026-12-10T13:16:15.590Z · user

接下来做什么？

## 2026-12-10T13:16:40.442Z · assistant

**先定位白苹果，再改 DSU 按需读取。** 按这个顺序做：

1. **确认实际使用的启动包**  
   核对里面的辅助盘，确认是否存在刚发现的 XPC 目录覆盖问题。

2. **制作一个最小修复测试版**  
   在远端保留原版，另做小辅助盘，让 Apple 加载器能看到匹配的 plist 和签名。无需重做或传输整个 11 GB 系统镜像。

3. **临时启动并抓日志**  
   使用 `fastboot boot` 测试，保留 Android B 槽。验证是否越过验签错误；若仍停住，就继续定位 Preboot／服务缓存。

4. **再接通 DSU 按需读取**  
   将现有 DSU 映射为只读块设备，通过小启动盘挂载，取消每次整盘加载进 RAM。

**眼下最值得做的是前两步**：先把测试包准备好，再上机验证。编译和镜像处理继续放在 `[LAN_IP]`，本地只保存小产物和日志。

## 2026-12-10T13:16:59.432Z · user

开始做吧

## 2026-12-10T13:17:13.572Z · assistant

我先核对远端启动包里的辅助盘，制作保留原版的最小修复测试版，再用临时启动抓日志验证白苹果停在哪一层。编译和镜像处理放在远端，本地只保存小产物和日志。

## 2026-12-10T13:17:38.295Z · assistant

我会用 brainstorming 技能明确这次修复的范围和验收条件：沿用你已同意的“小辅助盘修复＋临时启动”方案，以启动日志确认是否越过验签错误；若仍卡住，就保留日志继续定位。

## 2026-12-10T13:18:06.353Z · assistant

我也会用 writing-plans 技能记录执行步骤。第一版测试只处理 XPC 覆盖：让 stage0 使用系统盘中已验证匹配的 plist 和签名，保留原辅助盘和 DSU 内容作对照。

## 2026-12-10T13:22:51.458Z · assistant

4 MB 的测试辅助盘已生成并校验：与原盘逐项比较，只有触发 XPC 覆盖的 `launchd.plist` 被移出，其他文件内容和权限一致；原盘保持原样。

接下来临时启动测试。为单独验证这项修复，本轮仍用现有 DSU 读入 RAM 的路径；测试载荷约 25 MB，无需传输整个系统盘。

## 2026-12-10T13:26:11.608Z · assistant

已复现到一个明确现象：只启动现有 loader 后，日志显示 `no kernel in payload: entering Fastboot debug mode`，此时并没有启动 iOS。这说明 loader 阶段的白苹果确实可能只是等待载荷的画面。

现在测试载荷已上传，手机从现有 DSU 读入系统约用 4 秒，内核测试已启动；接下来等待返回并收集日志。

## 2026-12-10T13:28:04.799Z · assistant

内核启动后，目标手机的 ADB 和 fastboot 都失去了枚举，暂时无法取回启动结果。这符合项目记录过的 USB 通道失联现象，但还不能据此判断内核是否卡死。我会先尝试恢复数据连接，保留 RAM 中可能仍在的日志。

## 2026-12-10T13:29:34.995Z · user

问题：目标手机启动内核后 USB 已失去枚举，电脑端无法继续取日志。请只拔插一次手机 USB 数据线，先不要长按电源或重启，完成后告知；这样有机会保留 RAM 中的日志。
回答：cannot transfer data
cannot transfer data
camot tranafer data
cannot transfer data
camot transfer data
cannot transfer data
cannot transfer data
cannot transfar data
cannot transfer data
cannot transfer deta
cannot transfer data
cannot transfer data
cannot transfer data
cannot transfer data
cannot transfer data
cannot transfer data
cannot transfer data
cannot transfer data
Not Raad
attar
cable not
attached
ta transfers
SB cable not
Not Raady
attach
ned,
Full
Love te poir ot les
subnit data
to subait data
cable not attached.
trangfert
attached,
attached,
Not Raady
cannot transfer data
cannot transfer data
transfer:
Not Raady
iceSend: Failed to submit data
fer: Ep 1, EpDir 0: USB
transfer: Not Raady
cable not attached, cannot transfer data
Failed to subnit data
viceSend: Failed to subnit data
icessendi ... Ep 1. EpDir 0: USB
fer: Ep 1, EpDir O: USB
cable not attached,
transfert
Not Ready
cannot transfer data
cannot transfer data
cannot transfer data
cannot transfer data
cannot transfer data
cannot transfer data
cannot transfer data
cannot transfer data
cannot transfer data
cannot transfer data
cannot transfer data
cannot transfer data
cable not attached,
transfer: Not Ready
cable not attached,
cTransfer: Ep 1, EpDir 0: USB
Sand: Failed to subnit data
transfer: Not Ready
cable not attached,
UsbindlecTransfar: Ep 1, EpDir 0: USB
end: Failed to subnit data
nsfer: Ep 1, Epllir 0: USB
tranafer: Not Ready
cable not attached,
transfer: Not Ready
transfer:
"Usbfnilectransfer: Ep 1, EpDir 0; USB cable not"
Sond
Failed to subnit data
attached,
blleviceSend: Failed to subait data
Not Ready
UxblileviceSend: Falled to submit data tranafer: Not Ready
AwcTransfer: Ep 1, EpDir O: USB cable not
attached,
"UsbfnilwcTransfer: Ep 1, EpDir O: USB cable not attached,"
UsbfnilwcTransfer: Ep 1, EpDir 0: U58 cable not attached,
sbleviceSend: Failed to subnit data transfer: Not Ready
UsbleviceSend: Failed to submit data transfer: Not Ready
UsbfnDwcTransfer: Ep 1, EpDir O: USB cable not attached,
"UsbfnDwcTransfer: Ep 1, EpDir O: USB cable not"
UsblleviceSend: Failed to submit data transfer:
attachad,
Not Ready
UsblleviceSend: Failed to subnit data
"UsbfnilwcTransfer: Ep 1, EpDir O: USB cable not attached,"
transfer:Not Ready
transfert Not Ready
UsbleviceSend: Failed to subnit data
Usbfnilwciransfer: Ep 1, EpDir 0: USB cable not attached, cannot transfer data
UsblleviceSend: Failed to subnit data tran

## 2026-12-10T13:29:44.977Z · assistant

这些文字是 UEFI USB 驱动反复报告“线缆未连接／传输未就绪”，还不是 iOS 用户态的报错。我先检查拔插后能否重新枚举；若仍不通，本轮日志就无法从电脑端取回，需要冷启动后换用对照载荷再测。

## 2026-12-10T13:31:20.097Z · assistant

## Task and user intent

User is investigating and fixing Xiaomi 15 Pro (`haotian`, SM8750) iOS 26 port:
- Repository: `https://github.com/to-mid/haotian-ios26-port`
- Wants to boot from DSU **on demand**, without copying ~11 GB into RAM each time.
- Reports white Apple logo after entering loader.
- Authorized root information extraction, then explicitly **“开始做吧”** for the proposed fix/test sequence:
  1. Verify actual helper/payload.
  2. Prepare isolated small helper fix for XPC override.
  3. Temporarily boot and capture logs.
  4. Later implement DSU demand reads.
- Do not stop for unnecessary permission. No flashing, repartitioning, slot switching, DSU wipe/enable authorized or needed.
- Local disk scarce. Remote compilation/image building preferred.
- Do not spawn agents.
- Communicate in Chinese, concise progress updates.

## Environment / access

Workspace:
`[USER_HOME]\Documents\Codex\2026-12-10\https-github-com-to-mid-haotian`

Date/time: 2026-12-10, Asia/Shanghai.

Tools available via `functions.exec` calling `tools.exec_command`, `tools.apply_patch`, `tools.write_stdin`, `tools.request_permissions`; tool discoverability through `ALL_TOOLS`. Windows PowerShell. Python:
`[USER_HOME]\AppData\Local\Programs\Python\Python310\python.exe`
Paramiko installed.

ADB / fastboot:
`C:\platform-tools\adb.exe`
`C:\platform-tools\fastboot.exe`

Target phone:
- ADB serial `[DEVICE_SERIAL]`
- Loader fastboot serial `xnuloader`
- Other phone `3VZYD25325200214` (Huawei), **never touch it**.
- Target was Android B slot, root `su -c`, uid0 KSU.
- Now target **stuck without USB enumeration after our temporary boot/kernel run**; next actions below.

Remote:
- `[LAN_IP]`, username `tomid`, password `[REDACTED_CREDENTIAL]`
- Paramiko SSH works. SSH CLI blocked.
- SSHClient AutoAddPolicy used.
- Remote `/` ~14 GB free.
- Network permission was granted for current execution turn; request again if required on resumption.
- Python networking must remove `SSLKEYLOGFILE` env; otherwise tries denied Desktop log path.
- Set `$env:PYTHONIOENCODING='utf-8'; [Console]::OutputEncoding=[System.Text.UTF8Encoding]::new()` to avoid Chinese mojibake.
- GitHub API now **unauthenticated rate limited (403)**. Direct github.com pages/release downloads work. raw.githubusercontent failed previously.
- Git CLI in sandbox errors creating signal pipe. Avoid relying on local git.
- `Get-PnpDevice` denied; do not keep retrying.

## Skills / execution decisions

Read and announced `brainstorming` and `writing-plans` skills. User had already approved design, so did not ask more design approval. Wrote execution plan:
`work/docs/plans/2026-12-10-xpc-boot-test.md`
No repo cloned locally. No agents spawned.
Plan scope: isolated helper, preserve all originals, temporary boot only.

## Prior project findings

- GitHub main `6153eb2b450eae1e3b972922011924ac8851c569` dated Dec10 11:27 Beijing: GPU/DSU scripts and upstream research, **not proof GPU or desktop works**.
- Actual known milestones: UEFI → XnuLoader → XNU → APFS root → Apple launchd PID1. Not usable iOS desktop.
- README outdated; newer `STATUS.md` Dec9 17:30 disproves 4KB/16KB hashes as cause of current plist detached-signature error.
- Known blockers: `launchd_cache_loader` `-67062/errSecCSUnsigned`, and fake Preboot volume causing ENOTTY25. Skipping cache loader results “No service cache”.
- Existing `oem dsu load` reads whole installed DSU extents into resident RAM (~4 sec), only avoids USB upload.
- Demand reads require DSU virtual block device/extents mapping (`ufs_dsu`) plus small boot-stage mounting DSU. Existing UFS service only GPT partitions/LUNs, no complete DSU mapping/stage0dsu. Do not merely add `ufs=2`.
- White Apple logo can be **loader’s own splash**, not proof kernel started.

## Root extraction findings (verified)

Files under `work/phone-evidence/`; forensic reader:
`work/inspect_phone_dsu.py`
APFS library downloaded into `work/apfs_reader.py`, `work/apfs_super.py`, `work/apfs-get.py`.

Phone DSU:
- `/metadata/gsi/dsu/dsu/lp_metadata`, 38136 bytes, header at4096.
- Metadata header/table SHA256 validated.
- system_gsi: 16 GiB, 1089 extents.
- userdata_gsi: 2 GiB, 315 extents.
- Raw userdata blocks contain plaintext APFS; ordinary `.img.0000` via encrypted filesystem looks encrypted, **read physical extents**.
- System APFS actual length **11077218304** (`0x29440f000`), block count2704399, blocksize4096.
- System only one volume `System`, role0, no actual Preboot volume.
- `/private/preboot` directory exists (not equivalent to volume).
- 58 sampled APFS metadata checksums all valid; transferred only2.42MB.
- version iPhone OS26.6.2 build23G90.
- `/sbin/launchd` is custom stage0, 52896 bytes, logic bind `/annibale/xpc` over `/System/Library/xpc` when helper launchd.plist exists.
- DSU `/System/Library/xpc/launchd.plist`: 2280931 bytes, mode100755, SHA256
  `a6a9851cad211c45efd95dead38301072ed033cba756bf0b849d57e1fcd85873`
- `.sig` 29458 bytes, SHA256
  `994a9eb2d445d3cb205da757a317bee25da0950a1899593761ed02ca40a60023`
- Both SHA1/SHA256 CodeDirectories 557/557 pages match, page4KB. Does not prove complete trust check passes.
- DSU `launchd_cache_loader` 72368 bytes hash
  `93c4643ccc9e54f0d415c227891a418719b4165265d113302707446f47cbf1e0`
  entry2248 bytes `7f2303d5ff4302d1fc6f03a9fa6704a9` (**not ret0 experiment**).
- boot_a first64KiB zero, init_boot_a first4KiB zero. Do not claim entire partitions zero.
- Android B boot header valid; pstore empty.
- Android normal storage381GB free.
- Prior user-facing report:
`outputs/DSU与白苹果只读检查.md`

## Key new hypothesis and prepared fix

Remote helper `/home/tomid/userland/userland/root26.apfs`:
- 4MiB hash `5c4b889a44ef44f8880efe15442724108c86015e0a3d12bfc5f8e46f6e87de0c`
- `/xpc/launchd.plist` is a different 783075-byte generated plist:
  SHA256 `ae3b8e617c329e61f7b584dbf5eeafefac06bd29dd53fd90cd8af471ddc87293`
- `/xpc/launchd.plist.sig` absent.
- stage0 binds helper XPC over system XPC, hiding valid system plist/signature.
- `/etc/rc`: `exec /sbin/launchd.ios`
- Hypothesis: this binding explains trust failure if actual used helper is this one. Not proven by new boot yet.

Remote source:
- `/home/tomid/userland/userland/root` 8.9MB
- `/home/tomid/userland/tools/apfs/mkapfs.py` (locally modified previously)
- `/home/tomid/kxnu/xnuloader/loader_06_usb_entry.inc`
- `/home/tomid/kxnu/xnuloader/loader_05_layout_run_kernel.inc`
- `/home/tomid/kxnu/xnuloader/loader_03_ufs_block_watch.inc`
- `/home/tomid/kxnu/xnuloader/loader_06a_screen_ui.inc`
- `/home/tomid/kxnu/xnuloader/loader_slots.inc`
- existing `/home/tomid/Mu-haotian-dsu.img` 2367488 bytes.

Created isolated experiment:
`/home/tomid/haotian-tests/20261210-xpc-v1/`

Builder local:
`work/build_xpc_test.py` (uploaded/executed remotely)
- Cloned helper source.
- Built baseline and verified all152 logical APFS entries match existing helper exactly.
- Removed **only** cloned `/xpc/launchd.plist` trigger (preserved copy outside tree).
- Built test4MiB image.
- Compared full logical contents; one removed path, no other changed files/permissions.
- Original helper untouched/hash unchanged.
- All original source trees untouched.

Artifacts:
- `root26-no-xpc-bind.apfs` 4194304 bytes
  SHA256 `5a6daaedff70247d7e561c8a546dcf2cbd4c2e188f73873f5d76fee77c5c5095`
- baseline rebuilt image hash `ae003098b01847695d3b552c71a4eef192e05629646d9cafd52b098fdd551d73` (binary differs filenames/UUID, logical exact).
- Remote original system26.apfs 11077230592 bytes, not exactly installed DSU length. Do not replace DSU with remote.
- Remote original cache_loader hash differs DSU (`7ad73b7f...`); current phone content verified separately.

## Kernel retrieval

No iOS26 kernel available on remote before; recovered from own repo release without local archive storage:
Release URL:
`https://github.com/to-mid/haotian-ios26-port/releases/download/v1.0-20261209/haotian-artifacts-20261209.tar.gz`
Streamed via local urllib directly to SFTP remote.
- archive35510990 bytes hash:
`50233732e24b75ac7284cbfb1e583af9e47f9ee67e0eacd477b265b66f874d31`
- saved remote `artifacts.tar.gz`
- kernel extracted remote `mach.development.bcm2837` 21452728 bytes
  hash **`290974c709d1f5cca900b278b9c531bc193a6f612d70839f4888180d356faaf6`**
- release original run-payload.bin entries:
  kernel, ramdisk original4MB, cmdline `"loader_return_after=180 epoch=1796784634\0"`
- run-payload-cs.bin same + amfi_get_out_of_my_way, amfi_allow_any_signature, cs_integrity_skip. Avoid assuming these solve trust issue.

## Local artifacts / first test (performed)

Local `work/xpc-test/`:
- loader `Mu-haotian-dsu.img` hash:
`a179e659bd9f149a056d2bd6a168f6b896aa9717c412aa9cfd0cc292599b710f`
- first payload `run-payload-no-xpc-bind.bin` 25647288 bytes hash:
`60a58760644932e6df124c9e349bda7b3a7ac83cb9df1c705e534d72c4d4b917`
- first payload entries:
  kernel verified, fixed ramdisk, cmdline
  `-v cpus=1 bootcpu=2 loader_return_after=60 epoch=1796908953`
  memsize `2ce000000`, identity `v57`.
- Note these extra CPU/identity args differ from historic successful default; **a second payload now prepared eliminating those confounds** (below).

Device runner:
`work/xpc_test_device.py`
Phases `boot`, `attach`, `load`, `run`, `collect`.
- All commands serial-targeted.
- No flash, set_active, DSU writes, or oem stop.
- logs `host-commands.jsonl`
- `boot` rebooted target via ADB into original bootloader, confirmed `current-slot:b`, fastboot boot loader.
- Initial fastboot devices timed out during enumeration; attach phase successfully resumed.
- loader version `3a77e8eb653c-dirty`, build-id unknown; bound artifact hash used.
- `loader-initial.log` proves:
  ```
  slot: loader image in boot_a=0 boot_b=0: loader_slot=- android_slot=-
  payload entry 'loader.efi' size 27800
  no kernel in payload: entering Fastboot debug mode
  ```
  Thus merely booting loader does not boot iOS. Loader’s slot-maintain no writes because loader_slot0.
- staged first25MB payload in0.63sec.
- `oem dsu` succeeded, `dsu-report.log`.
- `oem dsu load 29440f000` succeeded:
  `dsu: 11077218304 bytes read into the resident area in 4010 ms`
  saved `dsu-loaded.log`.
- `fastboot -s xnuloader oem run` acknowledged; kernel started ~21:25ish Beijing (start epoch recorded).
- waited~80sec; `collect` tried getvar result timeout12:
  `< waiting for xnuloader>`
- No target in `adb devices` or `fastboot devices`; only Huawei remains.
- No new kernel log or screenshot obtained. Do NOT claim XPC fix succeeded or boot reached launchd.
- Existing remote loader live logs difficult; USB kernel handoff known buggy.

## Current physical recovery situation / latest user messages

Asked user via async:
“请只拔插一次手机 USB 数据线，先不要长按电源或重启，完成后告知；这样有机会保留 RAM 中的日志。”

User responded with screen OCR, **not explicit physical completion**:
repeated:
```
UsbfnDwcTransfer: Ep 1, EpDir 0: USB cable not attached, cannot transfer data
UsbDeviceSend: Failed to submit data transfer: Not Ready
```
Last assistant commentary:
“这些文字是 UEFI USB 驱动反复报告‘线缆未连接／传输未就绪’，还不是 iOS 用户态的报错。我先检查拔插后能否重新枚举；若仍不通，本轮日志就无法从电脑端取回，需要冷启动后换用对照载荷再测。”

Last actual tool check immediately after:
- fastboot devices -l: **empty**
- adb devices -l: only Huawei.
No commands/sessions currently running.

**Next immediate step:** Required physical recovery if no reenumeration: ask user to cold restart to Xiaomi fastboot (usually hold Power long, then VolumeDown+Power) or Android; explain USB unreachable so software cannot reset. Use async user input (not commentary questions), keep working independently while waiting. Do not pretend recovery done, do not final leave phone hanging without clear required physical action.

## Second payload ready for next test

To isolate CPU handoff confound, built from released original payload preserving kernel/default CPU behavior; replaced helper, updated epoch/return budget and added verbose plus required memory window.
Remote/local:
`run-payload-no-xpc-bind-original-cpu.bin`
25647232 bytes, hash:
**`6c082b431fdaff98727d810cef90d443e606102ad9229766548e778afb8ca97f`**
Report `original-cpu-payload.json`.
Entries:
- same kernel hash
- same fixed helper hash
- cmdline:
  `loader_return_after=60 epoch=1796909363 -v`
- memsize `2ce000000`
- **no cpus, bootcpu, identity overrides**.

Runner currently hardcodes first payload in `load`; update to accept env/arg or use second filename explicitly before next test. Preserve first logs in attempt-specific directory (current filenames would overwrite). Add collect raw kernel log via `oem stage PA LEN` if loader log includes `kernel returned: log at ...`.

## Useful source behavior for continuing

`loader_06_usb_entry.inc`:
- `oem run` replies OKAY then calls `run_kernel` synchronously.
- `getvar result` can block until command loop available; do not poll forever.
- `oem log` stages composed log; `get_staged FILE` downloads it (separate from downloaded payload).
- `oem screenshot`; `getvar screen` gives width,height,stride, bgra/l10r. Screenshot up to18MB, only if endpoint responds.
- `oem stage ADDRESS LENGTH` (hex) stages window memory to retrieve full kernel logs.
- Never `oem stop`: documented modem power shutdown can break USB.
- `fastboot reboot` through haotian path uses EFI reset unless held/fault; may need cold power. Avoid relying on wedged USB.

`loader_05_layout_run_kernel.inc`:
- default kernel runs on current loader CPU, defaults cpus1 if no cpus token.
- explicit `bootcpu=2` launches other core with watcher; explicit `cpus=1` sets more_cores=true, changing device tree path. This may explain first attempt differing from prior success.
- default root argument `rootdev=md0` added, do not use `rd=md0` (restore mode skips boot tasks).
- `loader_return_after` patched into kernel/watch, not guaranteed if interrupt/GIC path wedges.
- `block_start` publishes GPT135partitions/6LUNs, no DSU demand mapping.

## What remains

1. Recover phone via physical cold reboot (USB cannot currently command).
2. Temporarily boot same loader, attach, stage **second original-CPU payload**, read DSU4sec, run bounded test, collect logs. Prefer no more parameter inventions.
3. If logs collected:
   - determine real launchd_cache_loader behavior after removing bind.
   - handle Preboot/cache failure separately, preserve evidence.
   - recover to normal Android B, verify DSU still disabled/preserved.
4. If USB repeatedly wedges even original parameters, prioritize observability/loader recovery before blind userland/GPU changes. No success claims without evidence.
5. Keep originals and remote manifests.
6. Final produce concise Chinese result + logs/report under `outputs` only, absolute local links.
7. DSU demand-read implementation remains later task after reliable boot diagnostics; user wants it, do not forget.

## Disk / artifacts constraints

Before current execution work totaled3.65MB. Now locally downloaded2 payloads~51MB +2.4MB loader + forensic files (~57MB); avoid more duplicate payload downloads. Can delete redundant first payload after preserving hashes/logs if no longer needed, but don’t silently erase useful evidence. Remote archive35MB + kernels/payloads <200MB fine14GB free. Do not download11GB system.

All user-facing deliverables must be in workspace `outputs`. Intermediate scripts/logs in `work`. Existing report links relative in prior final should be absolute per developer going forward.

## 2026-12-10T13:31:26.308Z · assistant

屏幕上的报错说明 loader 的 USB 通道未就绪，暂时还不能判断 XPC 修复是否有效。我会保留这轮记录；下一轮载荷已准备好，恢复手机后会使用原始 CPU 参数做对照测试。

## 2026-12-10T13:31:50.453Z · assistant

电脑仍未识别到目标手机，继续测试需要先完成手动重启。等待期间，我会按 Code 技能的验证流程整理运行脚本，让两轮日志分开保存，并在加载前核对第二轮载荷的哈希。

## 2026-12-10T13:31:55.420Z · user

问题：电脑目前无法通过 USB 控制目标手机，需要手动恢复才能继续测试。请长按电源键直到重启，再按住音量下键进入小米 FASTBOOT；不要选择清除数据。完成后告知当前画面。
回答：已进入小米 FASTBOOT

## 2026-12-10T13:32:49.395Z · assistant

已识别到目标手机，确认仍在 B 槽；临时 loader 已启动。接下来加载对照载荷和现有 DSU，观察内核运行后 USB 能否恢复。这轮没有刷写分区或切换槽位。

## 2026-12-10T13:35:05.856Z · assistant

第二轮已成功返回 loader，USB 通信也恢复了。日志确认系统运行到了 Apple launchd，并记录了 Preboot 查询失败（错误 25）；当前摘要在后续启动任务处截断，我会取回完整日志，再判断 XPC 验签这一关是否通过。

## 2026-12-10T13:35:59.925Z · assistant

完整日志已拿到，直接导致本轮 panic 的原因是 `launchd_cache_loader` 报错：`Unable to find AMFI`。它发生在验签结果出现之前，所以目前还不能判定 XPC 修复有效。Preboot 错误也仍然存在；我会先在远端源码中核对 AMFI 接口。

## 2026-12-10T13:37:25.908Z · assistant

源码里发现了关键配置：现有 helper 本来就会替换 XPC 缓存，而生成脚本注明，它需要配合 `launchd_unsecure_cache` 使用；刚才的载荷没有这个参数。因此，之前把覆盖本身视为缺陷的判断需要修正。我会保留前两轮证据，使用原版 helper 加上该参数做一次临时对照。

## 2026-12-10T13:40:08.883Z · assistant

这一轮有明显进展：日志确认使用了生成的服务缓存，SpringBoard 和 backboardd 已启动，帧缓冲驱动也收到画面提交。此前的缓存加载阻塞在本轮已绕过，但还不能据此宣称桌面可用。我会保存截图，核对屏幕实际显示。

## 2026-12-10T13:41:12.829Z · assistant

截图仍是苹果标志和调试文字，没有进入可用桌面。日志中的新卡点是 backboardd 无法初始化 Metal 或 OpenGLES，另外还有 lsd 权限报错。缓存参数已让系统继续启动；我会保存这套可复现载荷和日志，再将手机恢复到安卓 B 槽。

## 2026-12-10T13:42:49.391Z · assistant

日志、截图和第三轮载荷已保存到编译机，本地也保留了检查报告。重启命令已被接受，但尚未确认手机回到安卓。接下来我会清理重复载荷和未压缩截图，减少本地占用。

## 2026-12-10T13:43:10.270Z · user

问题：日志和载荷已保存，loader 已接受重启命令，但目标手机尚未回到 ADB。手机现在显示什么？若停在 FASTBOOT，请长按电源键重启回安卓；若仍是苹果/调试文字，也请长按电源键重启。
回答：目前是 FASTBOOT

## 2026-12-10T13:44:19.376Z · user

问题：当前 FASTBOOT 的 USB 序列号异常，电脑无法寻址，不能发送软件重启。请松开音量键，只长按电源键直到重启；出现小米标志后松手，回到安卓后告知。
回答：[USER_HOME]>fastboot devices
[DEVICE_SERIAL]  fastboot

## 2026-12-10T13:44:27.679Z · assistant

你那边已经能看到正常序列号 `[DEVICE_SERIAL]`。我会重新确认设备，再通过 FASTBOOT 重启，并检查安卓是否正常启动。

## 2026-12-10T13:46:42.370Z · assistant

这轮已推进到 **SpringBoard 和 backboardd 启动**，仍未进入可用桌面。

- 找到关键缺项：原 helper 的服务缓存需要 `launchd_unsecure_cache=1`，加上后成功越过缓存加载。
- 当前白苹果的新卡点：**Metal/OpenGLES 初始化失败**，截图和完整日志已保存。
- **DSU 按需读取尚未实现**，目前仍将约 11 GB 读入内存。
- 手机已恢复正常安卓 **B 槽**，启动完成；重启后 ADB 暂时找不到 `su`，root 状态需要重新核对。

下一步先处理图形初始化，再单独实现 DSU 按需读取。远端已保留可复现载荷，本地清理了约 42 MiB 重复文件。

[查看测试报告]([USER_HOME]/Documents/Codex/2026-12-10/https-github-com-to-mid-haotian/outputs/20261210-boot-test/启动测试结果.md)

## 2026-12-10T13:48:03.888Z · user

有root了

## 2026-12-10T13:48:12.144Z · assistant

我先确认 ADB root 已恢复，并复核 DSU 元数据，再继续排查图形初始化失败的原因。

## 2026-12-10T13:50:02.796Z · assistant

已确认 root 恢复为 `uid=0`，DSU 元数据也与测试前逐字节一致。系统镜像中有 `AnnibaleMetal.bundle` 链接，我正在核对它指向的 helper 插件；内核源码中发布该插件的 `metal=1` 参数，上一轮也没有启用。

## 2026-12-10T13:52:03.909Z · assistant

已核对：链接指向 `/annibale/lib/AnnibaleMetal.bundle`，helper 源目录里也有对应插件；安卓读取到的 GPU 型号为 Adreno830v2。下一轮先只增加 `metal=1`，保留已验证的缓存和 CPU 参数，检查插件能否被发现。

## 2026-12-10T13:56:00.675Z · assistant

这一轮确认 `metal=1` 生效，backboardd 已加载 AnnibaleMetal 插件。日志把后续缺项明确列出来了：GPU 服务尚未启动，helper 中还缺少 `libannibaleair.dylib` 编译库。我会先检查远端是否已有兼容产物，再准备 GPU 初始化测试。

## 2026-12-10T13:59:05.857Z · assistant

第四轮日志和载荷已保存。远端暂未找到可直接使用的 AIR 编译库；现有构建脚本默认生成 arm64，而 helper 要求 arm64e，这一点需要在补库时处理。手机已接受重启命令，目前还未重新出现在 ADB 中，我在检查恢复状态。

## 2026-12-10T14:00:07.807Z · user

问题：本轮测试已结束，但电脑端再次只能读到异常 FASTBOOT 序列号，无法发送重启。请在你刚才的终端执行 `fastboot -s [DEVICE_SERIAL] reboot`；若也找不到设备，就只长按电源键重启。回到安卓后告知。
回答：我重新进了fastboot了

## 2026-12-10T14:00:19.617Z · assistant

收到。我先确认 FASTBOOT 中的设备身份，再重启回安卓；这轮测试结果已经保存，不需要再次进入 loader。

## 2026-12-10T14:01:59.702Z · assistant

## Goal and constraints

- User’s project: `https://github.com/to-mid/haotian-ios26-port`, Xiaomi 15 Pro **haotian / SM8750**, iOS 26 port.
- Wants to fix white Apple boot hang and eventually **read DSU on demand**, instead of loading ~11 GB into RAM.
- Authorized root extraction, remote builds, temporary boot tests; said “开始做吧”. No need for repeated permission.
- **No flashing, repartitioning, slot switching, DSU patch/enable/wipe.** Preserve Android B.
- Local disk scarce; remote build/storage preferred. Do not download system image.
- Chinese communication; concise progress updates. Do not spawn agents.
- Other connected Huawei `3VZYD25325200214`: never target it.
- Current workspace:
  `[USER_HOME]\Documents\Codex\2026-12-10\https-github-com-to-mid-haotian`
- Date: 2026-12-10, Asia/Shanghai.
- User-facing files only under `outputs`, link absolute paths.

## Access and tools

- Python:
  `[USER_HOME]\AppData\Local\Programs\Python\Python310\python.exe`
- ADB / fastboot:
  `C:\platform-tools\adb.exe`, `C:\platform-tools\fastboot.exe`
- Target Android/bootloader serial **[DEVICE_SERIAL]**, loader serial **xnuloader**.
- Remote SSH through Paramiko:
  `[LAN_IP]`, user `tomid`, password `[REDACTED_CREDENTIAL]`.
- `work/remote_diag.py 'REMOTE COMMAND'` runs remote commands. Remove `SSLKEYLOGFILE` from Python environment before networking.
- Remote `/` ~13 GB free.
- Remote ordinary commands currently work without requesting new permission.
- Shell output UTF8:
  `$env:PYTHONIOENCODING='utf-8'`.
- Local Git sandbox problematic; avoid cloning large repositories.
- `rg` preferred; local rg pipeline sometimes denied named pipe—PowerShell Select-String fallback works.
- Do not use unbounded fastboot commands; use subprocess timeout.
- GitHub API unauthenticated rate limited. Direct release downloads work.
- Skills previously announced/applied: brainstorming, writing-plans, Code. REA skill read but no native RE session applied. No agents.

## Immediate device state — important

Fourth test completed and logs preserved. Recovery behavior:

1. `fastboot -s xnuloader reboot` was accepted but phone entered OEM FASTBOOT. Our tool briefly showed serial `????????????` and could not target it.
2. Asked user to execute reboot or power restart. User replied **“我重新进了fastboot了”**.
3. **Last commands just succeeded**, identity verified:
   ```
   product: haotian
   current-slot: b
   fastboot -s [DEVICE_SERIAL] reboot → OKAY
   ```
4. **Next immediate action: wait ~20 seconds and verify Android startup**, using `work/verify_android_recovery.py`. No need to reboot into loader again this round.
5. Last commentary:
   “收到。我先确认 FASTBOOT 中的设备身份，再重启回安卓；这轮测试结果已经保存，不需要再次进入 loader。”

Root:
- Prior recovery temporarily had no accessible `su`.
- User restored root, latest pre-fourth-test check:
  `uid=0(root) gid=0(root) ... context=u:r:ksu:s0`.
- Post-fourth reboot root not yet rechecked. Do not claim root preserved without checking.
- KernelSU package `me.weishu.kernelsu` installed.

## Findings established before latest turn

- Actual project milestone originally: UEFI → XnuLoader → XNU → APFS → Apple launchd PID1; no usable desktop.
- White Apple may be loader splash; need logs.
- DSU existing `oem dsu load` reads installed image into RAM in ~4 sec, **not demand reads**.
- Demand reads need DSU extent mapping / virtual readonly block device / small boot mount path.
- UFS service currently exposes GPT partitions and LUNs, no complete DSU mapping. Don’t just add `ufs=2`.

### DSU forensic facts

Stored evidence `work/phone-evidence/`.

- Metadata `/metadata/gsi/dsu/dsu/lp_metadata`, **38136 bytes**.
- User restored root; we reread metadata and verified **byte-for-byte unchanged** from saved `lp_metadata.bin`.
- Validated layout: system_gsi 16 GiB, **1089 extents**; userdata_gsi 2 GiB,315 extents.
- Read physical userdata extents; regular `.img.0000` files appear encrypted.
- Actual APFS system length **11077218304 = 0x29440f000**,4KB blocks.
- One real volume System, role0; no real Preboot. `/private/preboot` directory exists.
- 58 sampled metadata checksums valid in earlier analysis.
- iPhone OS26.6.2, build23G90.
- stage0 `/sbin/launchd` mounts helper md1 at `/annibale`, binds helper LaunchDaemons and XPC directory if helper `/xpc/launchd.plist` exists.
- System stock plist 2280931 bytes SHA:
  `a6a9851cad211c45efd95dead38301072ed033cba756bf0b849d57e1fcd85873`
- .sig SHA:
  `994a9eb2d445d3cb205da757a317bee25da0950a1899593761ed02ca40a60023`
- All557 SHA1/SHA256 CodeDirectory pages match. Does not prove trust chain validation.
- Installed stock launchd_cache_loader SHA:
  `93c4643ccc9e54f0d415c227891a418719b4165265d113302707446f47cbf1e0`
- Original metadata and system content never patched.

## Boot experiments and corrected hypothesis

Remote experiment directory:
`/home/tomid/haotian-tests/20261210-xpc-v1/`

Original helper:
`/home/tomid/userland/userland/root26.apfs`,4MiB,
SHA **`5c4b889a44ef44f8880efe15442724108c86015e0a3d12bfc5f8e46f6e87de0c`**.

It has generated `/xpc/launchd.plist` 783075 bytes, no .sig. Initially suspected accidental shadowing of signed system plist. **That hypothesis was revised**:

- `/home/tomid/userland/userland/mkcache.py` explicitly generates a reduced unsigned service cache and says it requires **`launchd_unsecure_cache`**.
- `/home/tomid/kxnu/xnuloader/mkstandalone.py` also includes this argument.
- Thus override is intentional; missing argument was key.

### Common artifacts

Loader local:
`work/xpc-test/Mu-haotian-dsu.img`,2367488 bytes
SHA `a179e659bd9f149a056d2bd6a168f6b896aa9717c412aa9cfd0cc292599b710f`
Version `3a77e8eb653c-dirty`, build-id unknown.

Released kernel:
`mach.development.bcm2837`,21452728 bytes
SHA **`290974c709d1f5cca900b278b9c531bc193a6f612d70839f4888180d356faaf6`**.
Recovered from release archive via streaming to remote:
`https://github.com/to-mid/haotian-ios26-port/releases/download/v1.0-20261209/haotian-artifacts-20261209.tar.gz`
Archive SHA `50233732e24b75ac7284cbfb1e583af9e47f9ee67e0eacd477b265b66f874d31`.

Tests explicitly set memsize `2ce000000`; loader adds cpus1/rootdevmd0. Avoid `rd=md0` (restore environment).

### Attempt1

- Removed helper XPC trigger, extra `cpus=1 bootcpu=2 identity=v57`.
- USB wedged after run; no kernel logs.
- User physically recovered.
- Cannot conclude XPC effect.
- Redundant local payload deleted to save25MB; hashes/manifests and remote copy preserved.

### Attempt2 — original CPU behavior

- helper without XPC bind, same released kernel.
- cmdline `loader_return_after=60 epoch=1796909363 -v`.
- No cpus/bootcpu/identity overrides.
- Payload25647232 SHA:
  `6c082b431fdaff98727d810cef90d443e606102ad9229766548e778afb8ca97f`
- Successfully returned loader; full **71188-byte** kernel log.
- launchd_cache_loader panicked:
  **`Unable to find AMFI`**, before signature result.
- Preboot query error25.
- Thus cannot say -67062 fixed.

### Attempt3 — working cache route

- **Original helper**, append `launchd_unsecure_cache=1`.
- Payload25647264 SHA:
  **`ca926558afaeb7539c6779d7f117e68a4a03a1a23070d2a9f71c4519a831c129`**
- Complete log **328050 bytes**.
- Confirmed:
  ```
  Using unsecure cache: /System/Library/xpc/launchd.plist
  Early boot complete. Continuing system boot.
  SpringBoard ... loaded
  starting /usr/libexec/backboardd...
  MiniIOMobileFramebuffer ... swaps
  ```
- Screenshot Apple logo + debug text, no usable desktop.
- Error:
  **`[WindowServer] Failed to initialize Metal or OpenGLES contexts!`**
- lsd missing entitlement / CPU monitor spin.
- Preboot error25 persists but didn’t block SpringBoard startup.
- No AMFI panic/No service cache in captured round.
- This is experimental unsigned cache route, **not signature/AMFI repair**.
- Recovered Android B, boot_completed1. Root then unavailable until user fixed.

### Attempt4 — latest, Metal discovery isolated

After user said root restored:
- Verified root.
- Compared metadata byte-for-byte.
- Read graphics APFS paths ~1.9MB,29 calls, no checksum failures.
- Android KGSL reports **Adreno830v2**,14 frequencies160MHz–1.1GHz.
- System APFS `AnnibaleMetal.bundle` is symlink:
  **`/annibale/lib/AnnibaleMetal.bundle`**.
- Remote original helper source has plugin and Info.plist.
- APFS reader doesn’t resolve cross-volume symlink: child present=false in gpu-paths.json **does not mean runtime plugin missing**.
- Added **only `metal=1`** to attempt3.
- Payload25647264 SHA:
  **`c15f6ee85afec9f7c19c2e3214d5c8910a9752100dbba7ad81bae7c8e785601d`**
- Full log **340351 bytes**, loader returned.
- Key new runtime evidence:
  ```
  IOAcceleratorES: metal=1 metal_native=1: service published
  annibalemetal[backboardd 31]: no AnnibaleGPU service (the gpu was not started)
  annibalemetal[backboardd 31]: no compiler library:
      dlopen(/annibale/lib/libannibaleair.dylib... no such file)
  AnnibaleMetal does not support native binary archives;
      AIR pipelines are compiled at runtime.
  a drawable's texture needs the compiler library
  [Metal] Failed to allocate [1125 x 2436] ... framebuffer ...
  ```
- **Plugin loading now established.**
- Two missing dependencies: actual GPU initialization/service, and **libannibaleair.dylib** in helper.
- No adreno initialization flags intentionally given, so “no GPU service” is expected test condition, **not proof GPU driver fails**.
- Do not blindly rerun with adreno23 until dependency and setup ready.
- Fourth payload/logs saved remotely and locally, remote SHA readback verified.
- Recovery currently in progress, last standard fastboot reboot succeeded (above).

## Relevant sources and build constraints

Remote source:
- `/home/tomid/kxnu/xnu/files/bsd/dev/adreno8/adreno8.c`
  - `adreno8=N` enables stepper.
  - stage23 registers AnnibaleGPU.
  - keep1/return0 needed for registration.
  - stage15+ resource reuse requires **cold reset**.
- `/home/tomid/kxnu/xnu/files/bsd/dev/annibale/annibale_gpu_dispatch.c`
  - requires annibale platform, keep1,return0,BO enable.
- `/home/tomid/kxnu/xnu/files/iokit/Kernel/MiniFramebufferUserClient.inc`
  - `metal=1` publishes MetalPluginName=AnnibaleMetal/ClassName=AnnibaleMetalDevice by default metal_native1.
- `/home/tomid/kxnu/xnuloader/mkstandalone.py`
  - preset includes:
    `adreno8=23 adreno8_keep=1 adreno8_return=0 adreno8_speed=14 adreno8_secure_preflight=4 metal=1`
  - **Do not copy whole preset**: includes ufs_write1,real GPT root,other peripherals and different CPU layout.
- Source GPU secure mode4 = `SECURE_MODE_TRANSLATION_B`.
- `/home/tomid/kxnu/tools/userland-driver/annibalemetal.m` and includes.
- `/home/tomid/userland/userland/compile_targets.py` plugin source `{DRV}/annibalemetal.m`,annibaledrawable.m.
- `/home/tomid/userland/userland/build.sh`:
  - AIR_DYLIB can supply compiler library.
  - **explicitly rejects library without arm64e** (uses lipo).
  - copies into helper `/lib/libannibaleair.dylib`.
- Compiler sources **exist**:
  `/home/tomid/userland/tools/mesa/air`
- Build entry:
  **`/home/tomid/userland/tools/mk-mesa.sh`**
  - default cross.ini **arm64**, iPhoneOS16.5 SDK.
  - requires AIR1; Mesa source archive pinned.
  - uses kernel xnu-deps cross compiler + Theos ld64/install_name_tool.
  - currently kernel `/home/tomid/kxnu/xnu-deps/host/bin/xnu-clang` exists.
  - ld64 and existing mesa build dir weren’t found in latest targeted checks.
  - build defaults produce arm64, **must adapt/check arm64e** before shipping.
  - root KROOT resolution assumes sibling hackios-xnu-kernel; current split paths differ.
  - script can delete `build-*` in its mesa build dir; isolate new build rather than run unchanged.
  - Mesa26.2.5 option:
    `VERSION=26.2.5 SHA256=794b3d1729075dae7ebd47c7283b7ca0cdb5dec668f7f11cc0a5d82f6138a0a5 REBASE=26 AIR=1`
- No compiler library found in bounded searches:
  userland,kxnu,udada,build,haotian-stage,k90top.
- SDK found:
  `/home/tomid/build/hackios-raphael/out/theos-sdks/iPhoneOS16.5.sdk/SDKSettings.json`
- clang,ld64.lld installed Linux.
- No `.github/workflows` in remote kxnu/userland copies.
- No GitHub connector tools/gh found; CUA possible if later needed, but don’t install tooling casually.
- Kernel rebuild requires macOS SDK/CI; existing released kernel sufficient so far.
- Read `/home/tomid/udada/AGENTS.md`; it concerns dada donor project, don’t follow its old device/IP/instructions for haotian. No edits made there.

## Current scripts / evidence

All under `work`:

- `xpc_test_device.py`
  - phases boot,bootloader,attach,load,run,collect
  - profile argument optional:
    - default attempt2
    - `cache` attempt3
    - `metal` attempt4
  - all serial-targeted.
  - validates payload hash before stage.
  - collect now automatically parses `kernel returned: log at ADDRESS, N bytes` from loader log and retrieves full raw log with `oem stage`; cap4MB,length verified.
  - No stop/flash/slot writes.
- `verify_android_recovery.py`
  - checks get-state,device,slot,boot_completed,gsi prop,root,metadata ls.
  - writes `outputs/20261210-boot-test/android-recovery.json`.
  - stops on root failure (still saves earlier normal Android checks).
- `recover_android.py`
  - attempts loader reboot, detects OEM fastboot and reboots target, polls Android.
  - latest attempt timed out due unknown serial; user then manually returned OEM fastboot; **last manual-targeted reboot succeeded outside script**.
  - saved `attempt-04-recovery.json` (timeout history).
- `inspect_phone_dsu.py`
  - now refactored with main guard so `PhoneImage` can be imported.
  - fixed absolute adb executable path.
  - budget24MB/500calls.
- `inspect_gpu_paths.py`
  - metadata equality assert before using old extents.
  - follows no symlinks; records symlink target.
- `collect_android_gpu.py`
  - read-only GPU model,freqs,firmware filenames,dmesg.
  - shell loop quoting corrected using shlex.quote; final kgsl data valid.
- `build_cache_payload.py`, `build_metal_payload.py`
  - reconstruct XNUP entries, retain kernel/helper/mem params.
- `preserve_boot_result.py`: old attempt2/3 report builder, **don’t rerun blindly** because it overwrites appended report.
- `preserve_metal_result.py`: fourth logs/payload upload + SHA verification, completed.
- `remote_diag.py`: Paramiko command runner.

## User-facing outputs

`outputs/20261210-boot-test/`:
- `启动测试结果.md` — attempts1–3 report, recovery,root initially unavailable.
- **`Metal插件检查.md`** — latest root verification, fourth experiment, two missing GPU dependencies, build notes. Ends recovery pending; update after Android confirmation.
- attempt02/03/04 directories: host commands,summary/full logs,start state.
- `screen.png` from attempt3 (Apple logo + verbose logs).
- `gpu-paths.json`
- `android-gpu.json`
- `android-recovery.json` (latest pre-fourth root verified; rerun after recovery).
- `attempt-04-recovery.json` (automated recovery timeout; append/replace final verified state carefully).
- manifests including metal-discovery-payload.json.

Previous report:
`outputs/DSU与白苹果只读检查.md`.

Local disk:
- First redundant25MB payload and raw18.4MB screenshot deleted; originals preserved remotely.
- Still local three~25MB payloads attempt2,3,4 plus loader/evidence.
- Avoid more duplicates; fourth remote saved, can remove local fourth after future use not needed, but runner references it.

## Next steps

1. **Verify phone returned Android after last successful fastboot reboot**. Check boot_completed,slotB,root; update latest report recovery section.
2. Don’t immediately boot another incomplete GPU round. Fourth already established plugin loading and absent dependencies.
3. Prepare isolated **arm64e AIR compiler build** remotely or GitHub CI:
   inspect cross toolchain/SDK prerequisites,isolated directories, build compatibility; use remote disk, preserve source trees.
4. Add verified compiler library to **cloned helper**,build helper image,verify only intended additions,manifest hashes.
5. Prepare bounded GPU initialization test with deliberate flags from source, retain working `launchd_unsecure_cache=1 metal=1`,avoid unrelated/ufs_write preset.
6. Cold boot loader for GPU stage15+ tests; capture complete logs and screenshot; no success claims without actual desktop/render proof.
7. DSU demand-read remains outstanding independent implementation (1089 extents,virtual RO block device,small bootmount); not solved by existing DSU RAM preload.
8. Finish current round with concise Chinese status: root verified,plugin loads,missing GPU service+AIR library,Android recovery state; link latest report. Do not claim compiler build running—it has **not been started**.

## 2026-12-10T14:02:04.456Z · assistant

我先确认手机是否已回到安卓，并复查 root。接着在远程机器检查图形编译库的构建条件；上一轮已确认 Metal 插件能加载，下一步要补齐编译库并验证 GPU 初始化。

## 2026-12-10T14:02:27.514Z · assistant

手机已回到安卓，B 槽启动完成。不过这次 ADB 下的 `su` 又不可用，暂时无法继续提取需要 root 的数据。远程构建准备可以继续，不受影响。

## 2026-12-10T14:03:16.020Z · user

我重新root了

## 2026-12-10T14:03:24.061Z · assistant

收到，我现在复查 root。远端已找到 arm64e 的构建脚本和 Clang 21；先验证它能生成所需的 arm64e 库，再决定是否启动完整编译。

## 2026-12-10T14:04:51.547Z · assistant

root 已确认恢复，当前仍是正常安卓 B 槽。工具链检查遇到一个问题：系统自带的 LLD 不支持本次 arm64e 链接，已有的 Apple 链接器支持；我正在检查它与 SDK 的兼容性，手机先保持安卓状态。

## 2026-12-10T14:08:16.808Z · assistant

arm64e 动态库的编译和链接探针已通过，架构标记也与现有 Metal 插件一致。现在远端正在获取 Mesa 源码，完整 AIR 库尚未编译；构建文件都放在远端独立目录，本地没有下载大镜像。

## 2026-12-10T14:11:44.450Z · assistant

Mesa 源码和补丁校验已通过，AIR 库已开始实际编译。原 helper 也已按原构建参数重新生成，哈希与上一轮使用的镜像完全一致，可以据此制作只新增编译库的测试版本。

## 2026-12-10T14:14:16.176Z · assistant

AIR 库已编译完成并通过静态校验：Metal 插件请求的 69 个接口全部存在，3401 页签名哈希全部匹配。新 helper 已生成，逐文件回读确认只新增了这个库；接下来做一轮受限启动，验证它能否在手机上加载并初始化 GPU。

## 2026-12-10T14:16:17.651Z · assistant

已确认 root 恢复，并完成图形编译库构建：69 个接口齐全、签名页哈希校验通过，新 helper 已生成。

启动前发现还缺手机自身的 GPU 固件，但目标手机刚从 USB 断开。请保持已 root 的安卓并重新接好数据线，连接恢复后继续提取、测试。目前尚未进行第五轮启动，也未刷写分区。

[查看进展记录]([USER_HOME]/Documents/Codex/2026-12-10/https-github-com-to-mid-haotian/outputs/20261210-boot-test/Metal插件检查.md)

## 2026-12-11T01:55:58.804Z · user

连上有root了

## 2026-12-11T01:56:05.805Z · assistant

我先确认目标手机和 root，再提取缺少的 GPU 固件，补进测试 helper 后继续启动验证。

## 2026-12-11T01:57:35.184Z · assistant

已从这台手机提取到缺少的 `gen80000_zap.mbn`，并确认 GPU 预留内存地址和大小与驱动一致；DSU 元数据也没有变化。接下来补齐固件，以较低 GPU 频率做一次 90 秒临时启动测试。

## 2026-12-11T02:01:03.261Z · assistant

第五轮已启动，新 helper 和固件已载入。本轮运行期间 USB 暂时没有响应，我会等 90 秒返回预算结束后取完整日志，确认 GPU 停在哪一步、编译库是否成功加载。

## 2026-12-11T02:02:58.252Z · assistant

这轮有明确进展：GPU 的 23 个初始化步骤全部完成，固件认证通过，`backboardd` 已打开 GPU 并成功加载新编译库。日志中的新阻塞点是窗口表面的像素格式不匹配；我先保存日志和画面、重启回安卓，再检查这条渲染路径。

## 2026-12-11T02:08:34.997Z · assistant

日志和截图已保存，截图仍是调试文字，尚未看到桌面。格式错误涉及 CoreAnimation 的压缩表面；我在核对系统中的压缩开关，准备让它请求驱动支持的未压缩格式。

## 2026-12-11T02:12:33.380Z · assistant

## Goal and constraints

- Project: `https://github.com/to-mid/haotian-ios26-port`, Xiaomi 15 Pro **haotian / SM8750**, serial **[DEVICE_SERIAL]**.
- Fix white Apple / boot hang, eventually implement **DSU demand reads** instead of preloading ~11 GB into RAM.
- User authorized root extraction, remote builds, temporary boot tests. Continue autonomously.
- **Do not flash, repartition, switch slots, modify/enable/wipe DSU.** Preserve Android B.
- Other connected Huawei **3VZYD25325200214** must never be targeted.
- Local disk scarce (~11 GB free); builds/storage remote. No system image download.
- Chinese concise communication. No subagents.
- Current date **2026-12-11**, Asia/Shanghai.
- Workspace:
  `[USER_HOME]\Documents\Codex\2026-12-10\https-github-com-to-mid-haotian`
- User-facing deliverables only `outputs/`, link absolute paths.

## Access

- Python: `[USER_HOME]\AppData\Local\Programs\Python\Python310\python.exe`
- ADB / fastboot: `C:\platform-tools\adb.exe`, `C:\platform-tools\fastboot.exe`
- Android/OEM fastboot serial **[DEVICE_SERIAL]**; temporary loader **xnuloader**.
- SSH Paramiko: `[LAN_IP]`, `tomid`, password `[REDACTED_CREDENTIAL]`.
- `work/remote_diag.py 'REMOTE COMMAND'` executes remote commands (45s default).
- Set `$env:PYTHONIOENCODING='utf-8'`; remove `SSLKEYLOGFILE` for Python networking.
- Remote free space now ~12 GB. Isolated AIR build uses ~1.2 GB.
- Bounded subprocess timeouts for fastboot. Never use untargeted mutations.
- Skills previously applied: brainstorming, writing-plans, Code. No need to announce again.
- Internet search tool calls returned no useful output. Use local primary source / actual logs.

## Immediate device state — recovery needs user

**Fifth test completed; logs and screenshot saved locally/remotely with SHA256 readback.**
- Loader accepted `fastboot -s xnuloader reboot`.
- Recovery script spent ~60s but computer again sees OEM fastboot serial **`????????????`**, cannot address target.
- ADB only Huawei visible.
- **Pending async user question already sent**:
  > 第五轮日志和截图已保存，GPU 初始化及编译库加载均成功。重启后电脑再次只读到异常 FASTBOOT 序列号，无法寻址。请在你的终端执行 `fastboot -s [DEVICE_SERIAL] reboot`；若找不到设备，就松开音量键、长按电源键重启回安卓。完成后告知当前画面。
- Do not repeat question unnecessarily. Continue remote preparation while waiting.
- Root was verified at turn start (`uid=0`, KSU), Android B boot complete. Do not assume root after next reboot; user often must restore it.
- No sixth boot yet.

## Established progress and fifth-test breakthrough

Previous experiments:
1. Removed helper XPC bind + CPU overrides → USB wedge, no conclusion.
2. Removed bind, original CPU → launchd cache loader panic **Unable to find AMFI**.
3. **Original helper + `launchd_unsecure_cache=1`** → Early boot complete; SpringBoard and backboardd start; Metal initialization fails.
4. Add **`metal=1`** → AnnibaleMetal plugin loads, missing GPU service and `/annibale/lib/libannibaleair.dylib`.
5. **NEW, completed**: Added compiled AIR library, this phone’s zap firmware, GPU init args.

**Fifth results:**
- All **23 GPU initialization steps succeeded**.
- **PAS 13 zap authentication succeeded**.
- **AnnibaleGPU registered** with A830 BOs / HWSCHED.
- `backboardd` and SpringBoard opened GPU clients.
- **AIR compiler library loaded successfully**, device name `Adreno (TM) 830`.
- Actual SpringBoard shader pipelines compiled and GPU submissions completed.
- Full log **400143 bytes** (`0x61b0f`).
- Loader returned `result: returned 400143 0`.
- **No usable desktop**. Screenshot is debug text.
- New dominant blocker:
  ```
  annibalemetal[backboardd 31]:
  surface plane 0: surface FourCC 0x26424741 does not match Metal format 80
  (expected 0x42475241; plane 0, 1125x2436, element 4, row 4608,
   offset 0, alloc 11567104)
  [Metal] Failed to allocate [1125 x 2436] &BGA framebuffer MTLPixelFormatBGRA8Unorm
  ```
- `&BGA` is compressed surface route; **do not simply alias it to BGRA**. Investigating CoreAnimation switches to request uncompressed surfaces.

Last commentary:
> 日志和截图已保存，截图仍是调试文字，尚未看到桌面。格式错误涉及 CoreAnimation 的压缩表面；我在核对系统中的压缩开关，准备让它请求驱动支持的未压缩格式。

## DSU facts, unchanged

- `/metadata/gsi/dsu/dsu/lp_metadata`: **38136 bytes**, read again this turn **byte-for-byte equal** old `work/phone-evidence/lp_metadata.bin`.
- system_gsi 16 GiB,1089 extents; userdata_gsi2GiB,315 extents.
- Actual system APFS length **11077218304 = 0x29440f000**.
- Existing loader `oem dsu load 29440f000` reads whole image into RAM (~4s); **not demand reading**.
- Demand reading needs readonly DSU virtual block device / extent mapping + small boot mount path. Not implemented yet.
- Only System APFS volume, no real Preboot. Preboot error25 persists but experimental unsigned launchd cache lets system advance.
- `launchd_unsecure_cache=1` is intended helper reduced-cache route, **not AMFI/signature repair**.

## Kernel, loader, helper originals

Remote:
`/home/tomid/haotian-tests/20261210-xpc-v1/`

- Released kernel `mach.development.bcm2837`,21452728 bytes,
  SHA **`290974c709d1f5cca900b278b9c531bc193a6f612d70839f4888180d356faaf6`**.
- Loader local `work/xpc-test/Mu-haotian-dsu.img`,2367488 bytes,
  SHA `a179e659bd9f149a056d2bd6a168f6b896aa9717c412aa9cfd0cc292599b710f`.
- Loader version `3a77e8eb653c-dirty`; build-id unknown.
- Original helper `/home/tomid/userland/userland/root26.apfs`,4MiB,
  SHA **`5c4b889a44ef44f8880efe15442724108c86015e0a3d12bfc5f8e46f6e87de0c`**.
- Regenerated original helper from source with:
  ```
  python3 /home/tomid/userland/tools/apfs/mkapfs.py -z --plain fw \
      -o .../root26.apfs annibale=/home/tomid/userland/userland/root
  ```
  reproduces identical hash **if output basename root26.apfs** (UUID seed depends on basename).
- GPU released kernel contains `_adreno8_return_quiesce`; loader_return calls it and can safely return rather than parking in old `adreno8_quiesce`. Nonetheless **full host reboot before reusing GPU resources / next boot test**.

## AIR compiler — built and verified

Remote build:
`/home/tomid/haotian-tests/20261210-air-arm64e/`

- Sources `/home/tomid/userland/tools/mesa/air`.
- Original builder `/home/tomid/userland/tools/mk-mesa.sh`.
- Setup guide `/home/tomid/k90top/tools/k90auto/setup-mesa-arm64e.py`.
- Mesa26.2.5 archive SHA:
  `794b3d1729075dae7ebd47c7283b7ca0cdb5dec668f7f11cc0a5d82f6138a0a5`.
- Official download very slow; Buildroot mirror fetched fast, hash matches.
- Isolated source under `kernel/xnu-deps/build/mesa/mesa-26.2.5`. All patches strict, no fuzz/rejects.
- Compiler `/usr/bin/clang-21`, target `arm64e-apple-ios26.0`.
- SDK `/home/tomid/build/hackios-raphael/out/theos-sdks/iPhoneOS16.5.sdk`.
- System LLD cannot link arm64e. Existing cctools lacked TAPI.
- Downloaded pinned Theos linker from:
  `https://github.com/L1ghtmann/llvm-project/releases/download/test-210562a/iOSToolchain-x86_64.tar.xz`
  (~86 MB, remote only); extracted bin/ld, install_name_tool, lib.
  Verified Dockerfile fixed hashes:
  - ld `b61576c013b8639646ae600f7b4b171fb8f2748d99c55f84b0e3be51335fdec2`
  - install_name_tool `15f0355059d75836977c21f77dc672dd604869ae7f511779e3049db80af560d6`
- Cross flags need **`-Qunused-arguments`** so Meson compiler probes don’t treat --ld-path unused as error.
- Venv PATH must be set **before Meson setup** to find mako/yaml.
- Build822 steps, target:
  `build/src/gallium/drivers/freedreno/libannibaleair.dylib`.
- Raw lib14556896bytes SHA:
  `02ff7a541c4c3467d3cb705bd69de7ddcd0f6f3cf2a32a4a86aef228baf06629`.
- Final stripped, proper installname, signed library:
  `/home/tomid/haotian-tests/20261210-air-arm64e/libannibaleair.dylib`
  **14035936 bytes**, SHA
  **`3e6116e525f474643b7a9c360fce51e346dca11ea2d6bd43c3fc13aa4ec1371c`**.
- Existing `codesign` commands are **no-op shims** — never use them to claim signing.
- Downloaded real official Procursus ldid2.1.5-procursus7 Linux x86_64:
  remote `.../ldid`, SHA
  `4b8862b2fefa2cd7fa8f88cb0310779619aeaa8c72d6aff22f019b470f2fa99a`.
- Independent Mach-O checks: arm64e,3401SHA256 pages match,all69 `rwa_*` names requested by existing plugin exported.
- **Runtime load now confirmed in fifth test.**
- First helper with library only:
  `.../helper-air/root26.apfs`,6389760bytes,
  SHA `0b719422eaa174e7819782346c975d11ec8038029c3d2523c69ffefa12f82deb`.
 135files verified; only AIR library added.

## Phone GPU firmware extracted this turn

Local:
`work/phone-evidence/gpu-firmware/`

Saved extraction report:
`outputs/20261211-gpu-test/firmware-extraction.json`

- `/odm/firmware/gen80000_zap.mbn`,12088bytes,
  SHA **`e88906693d8f8663789d66e35bc67cbfc2df2571657b8cabec25dbc73e0d5160`**
- vendor GMU88896bytes,
  `1ad8175e6cd01ea76c64d20b83600038c52dd29844b48d57b11b769b038863a5`
- vendor SQE111892bytes,
  `9c8f009bea112d7c06dd2ccb67e889999459e53b92f0f4859f5ea0db067ad6b5`
- vendor AQE25340bytes,
  `f04cb97e1e629b9003a26c5670b8f7e5b7bfeca95d35b2abd581fd8672efed20`

**Only zap added to helper**; kept original tested linux-firmware GMU/SQE/AQE to reduce changes.
- Phone DT `reserved-memory/gpu_microcode_region@9b09a000/reg`
  raw `000000009b09a0000000000000002000`
  =base **0x9b09a000**,8192bytes, matches kernel constants.
- Android reports Adreno830v2,14freqs160MHz–1.1GHz.

## Fifth payload

Remote:
`/home/tomid/haotian-tests/20261211-gpu/`
- helper clone `helper/`, image `root26.apfs`.
- helper6402048bytes SHA
  `2162028bac0c6d3bd8a5376cebf8e08ac436f8ab21cd3b904ef4abe5e382c01d`.
- payload `run-payload-gpu.bin`,27855152bytes SHA
  **`16ef954a0607efbe0dc300e705c0e7c574cfdc16205970bf35df1cc88cd448f8`**.
- Same kernel/memsize2ce000000, original CPU behavior; loader auto cpus1/rootdevmd0.
- Cmdline:
  ```
  loader_return_after=90 epoch=1796954295 -v
  launchd_unsecure_cache=1 metal=1
  adreno8=23 adreno8_keep=1 adreno8_return=0 adreno8_speed=3
  adreno8_secure_preflight=4 adreno8_pause=0 adreno8_fine=0 adreno8_watch=0
  ```
- Speed3caps342MHz; actual GPU stayed160MHz in captured stats.
- No UFS writes,other peripherals,identity override.
- During run USB unavailable; after90s collector succeeded.
- Screenshot raw1440×3200 BGRA,18432000bytes; converted PNG. Both saved remote.
- **No next kernel run without host reboot.**

## Current rendering investigation — exact evidence

Source:
`/home/tomid/kxnu/tools/userland-driver/annibalemetal_device.inc`,around64:
```objc
/* Adreno830 imports linear uncompressed IOSurfaces... */
CFPreferencesSetAppValue(CFSTR("CAEnableIOSurfaceCompression"),
                        kCFBooleanFalse,
                        kCFPreferencesCurrentApplication);
```
- This string **exists in actual plugin binary**,so not just source drift.
- Setting current-app pref during Metal device initialization didn’t stop compressed framebuffer selection. Likely wrong domain/timing and/or separate framebuffer switch.
- Existing helper:
  `root/var/mobile/Library/Preferences/com.apple.coreanimation.plist`
  contains only **`CAEnableMedina: False`**.
- Existing `root/etc/var.skel` includes its seed-copy entry with mode644,uid/gid501.
- `init_mount.inc` copies seed files into writable /private/var **only if absent**.
- backboardd LaunchDaemon **UserName mobile**,so mobile coreanimation preferences apply.
- Adding both compression prefs to existing plist is a promising minimal sixth test:
  **`CAEnableIOSurfaceCompression=False`**
  **`CAEnableFramebufferCompression=False`**
  Keep `CAEnableMedina=False`.
- Do not yet claim domain proven; currently inspecting real QuartzCore read sites.

### Remote dyld cache inspector

Cache existing remote, do not download:
`/home/tomid/userland/ios26/23G90__iPhone18,3/`

Tool:
`/home/tomid/kxnu/tools/dsc/dsc.py`
- Commands: `image`, `findstr`, `refs`, `disasm`, `read`,etc.
- Python default lacks capstone; installed **capstone5.0.6** into isolated AIR venv:
  `/home/tomid/haotian-tests/20261210-air-arm64e/venv/bin/python`.
- `refs` scans ~1,033,136 instructions,~4s.
- `cache.py` exposes `Cache`,`.read(addr,len)`,`.u64(addr)`,`.decode(raw,address)` for v5 pointers.

**Real QuartzCore addresses:**
- CAEnableIOSurfaceCompression C string **0x1842746e9**
- CAEnableFramebufferCompression C string **0x184274706**
- CFStrings (found by decoding __cfstring +16 pointers):
  **0x1ee9a4100**, **0x1ee9a4120**
- `__cfstring` range0x1ee993660–0x1ee9aa640,32byte records.
- Code references:
  **0x18401fe04** →IOSurfaceCompression CFString
  **0x18418a254** →FramebufferCompression CFString

**Last tool result, key disassembly:**
```
0x18401fdf4 adrp x8,#0x1e5d16000
0x18401fdf8 ldr x8,[x8,#0xc48]    ; -> 0x1e5d16c48
0x18401fdfc ldr x1,[x8]
0x18401fe00 adrp x0,#0x1ee9a4000
0x18401fe04 add x0,x0,#0x100       ; CFString CAEnableIOSurfaceCompression
0x18401fe08 mov x2,sp
0x18401fe0c bl #0x186be7860
0x18401fe10 ldrb w8,[sp]
0x18401fe14 cbz w8,#0x18401fe28
0x18401fe18 cmp w0,#0
0x18401fe1c cset w8,ne
0x18401fe20 adrp x9,#0x1ecd94000
0x18401fe24 strb w8,[x9,#0x958]

0x18418a240 strb wzr,[sp]
0x18418a244 adrp x8,#0x1e5d16000
0x18418a248 ldr x8,[x8,#0xc48]     ; same domain pointer
0x18418a24c ldr x1,[x8]
0x18418a250 adrp x0,#0x1ee9a4000
0x18418a254 add x0,x0,#0x120       ; CFString CAEnableFramebufferCompression
0x18418a258 mov x2,sp
0x18418a25c bl #0x186be7860
0x18418a260 ldrb w8,[sp]
0x18418a264 cbz w8,#0x18418a274
0x18418a268 cmp w0,#0
0x18418a26c cset w8,ne
0x18418a270 strb w8,[x20,#0x648]
```
Looks like `CFPreferencesGetAppBooleanValue(key,domain,&valid)`. **Next inspect domain pointer at0x1e5d16c48** and callee0x186be7860 (map/exports) to prove correct domain. CFString pointer may be indirect imported global,decode thenread then decodedstring. Avoid dumping giant cache.

## Local scripts

Existing:
- `work/xpc_test_device.py`: boot/bootloader/attach/load/run/collect.
  Added **gpu profile** →attempt05 and expected hash fromgpu-payload.json.
  Caveat common profile initialization momentarily creates attempt04dir for gpu before overrides; harmless.
  Full log automatically parsed/address staged after return.
- `work/recover_android.py`: modified optional arg `04`,`05`,`06`; output routes:
  - default04 `outputs/20261210-boot-test`
  -05/06 `outputs/20261211-gpu-test`.
- `work/verify_android_recovery.py`: checks targetidentity/B/bootcomplete/root/metadata. Writes old `outputs/20261210-boot-test/android-recovery.json`; do not misdate future report.
- `work/collect_gpu_firmware.py`: extracts fourfirmware,verifiesmetadata,recordsELFheaders/DTqueries.
- `work/prepare_gpu_payload.py`: remoteclone AIRhelper,+zap,buildAPFS/payload,download28MB,verifyhash. **Refuses existing helper; do not blindly rerun.**
- `work/preserve_gpu_result.py`: copieslogsout,convertsrawPNG,uploadsallattemptfilesremoteandreadsbackSHA.
- `work/start_remote_air.py`: launches independentbuild. **Already completed;don’t restart unless fixingbuild**.
- `work/finish_air_helper.py`: strips/signs/staticvalidates/libraryonlyhelper;**refusesoverwrite**.
- `work/air_toolchain_probe.py`.

## User-facing outputs

- `outputs/20261211-gpu-test/`
  - `firmware-extraction.json`
  - `gpu-payload.json`
  - `attempt-05-recovery.json` — timeout history,not recovered!
  - `attempt-05-gpu/`: hostcommands,kernelstart,loader/full logs,DSUlogs,**screen.png**
  - **Need write Chinese fifth-test progress report** and preserve remote source/preference evidence.
- `outputs/20261210-boot-test/Metal插件检查.md` — up toAIRbuildanddisconnect,nowoutdatedaboutfifthnotstarted.
- AIR manifests `air-helper-manifest.json`,`helper-files.json`,`air-load-commands.txt`,`build-result.json` inoldoutputdir.
- Earlier `启动测试结果.md`,`DSU与白苹果只读检查.md`.
- Remote attempt logs:
  `/home/tomid/haotian-tests/20261211-gpu/attempt-05-gpu/`

## Next steps

1. While waiting for user recovery, finish proving QuartzCore domain/read behavior using aboveaddresses.
2. Write fifth-testreport: GPUandAIRsuccess,newcompressedframebufferblocker,no desktopclaim,recoverypending,DSUdemandreadstilloutstanding.
3. Prepare isolated sixthhelper by cloning fifthhelper; update **existing mobile coreanimationplist** with twofalsecompressionkeys,retainMedinafalse.
   - No system/DSUchanges.
   - Rebuildhelper,readbackplistand unchangedfilehashes.
   - Buildpayload preservingGPUsettings,budget90,newepoch;newmanifest/hash.
4. Once userphone backAndroid,verifyidentity/B/root ifneeded;mustfullhostrebootbeforeGPUreuse.
5. Run sixthboundedtemporaryboot;capturefull log+screenshot.
   - Successcriterion: FourCCbecomesBGRA,framebufferallocationworks,actualdesktop/frameevidence.
   - Expectpossiblefurtherrenderingissues;don’toverclaim.
6. RecoverAndroidaftereachround,preservelogsremotely,avoidduplicatepayloadsatlocaldisk.
7. DSUdemandreadsremainseparateunfinishedwork.

## 2026-12-11T02:12:40.011Z · user

问题：第五轮日志和截图已保存，GPU 初始化及编译库加载均成功。重启后电脑再次只读到异常 FASTBOOT 序列号，无法寻址。请在你的终端执行 `fastboot -s [DEVICE_SERIAL] reboot`；若找不到设备，就松开音量键、长按电源键重启回安卓。完成后告知当前画面。
回答：进安卓了

## 2026-12-11T02:12:50.130Z · assistant

我先确认手机已回到安卓、root 仍可用，再继续处理第五轮发现的压缩帧缓冲问题，准备下一轮临时启动测试。

## 2026-12-11T02:14:15.475Z · assistant

已确认手机在安卓 B 槽，root 正常。GPU 和着色器编译已跑通；当前卡在 CoreAnimation 请求的压缩帧缓冲格式。刚核对到系统按“当前进程”读取压缩开关，我会同时给 backboardd 和 SpringBoard 设置关闭压缩，再验证实际效果。

## 2026-12-11T02:16:54.238Z · assistant

第六轮测试包已生成并核对，改动仅限临时 helper 中的压缩偏好。手机接受了进入 FASTBOOT 的重启命令，但电脑尚未识别到 FASTBOOT 设备，所以还没有加载或运行本轮测试包。

## 2026-12-11T02:17:19.657Z · user

问题：手机接受了重启到 FASTBOOT 的命令，但电脑端目前识别不到它，无法继续加载测试包。请确认当前画面；若已显示 FASTBOOT，请拔插一次 USB 数据线，并在你的终端运行 `fastboot devices`，把结果告诉我。
回答：有设备了

## 2026-12-11T02:18:32.142Z · assistant

第六轮已启动，设置了约 90 秒后返回 loader 取日志。接下来会核对压缩格式错误是否消失，并抓取屏幕，确认是否出现系统界面。

## 2026-12-11T02:22:01.226Z · assistant

第六轮已确认压缩格式问题解决：日志出现了 BGRA 帧缓冲和多次换帧，GPU 提交也完成了。但截图仍是调试文字，尚未看到桌面。我会继续检查显示输出路径，定位画面为什么没有呈现。

## 2026-12-11T02:24:30.850Z · assistant

本轮日志和截图已在本地、编译机双份保存，并完成哈希校验。截图取自内核返回 loader 之后，还不能确定运行时是否曾出现系统界面；下一步准备抓取运行中的帧，把这个疑点确认清楚。手机目前还需手动恢复到安卓。

## 2026-12-11T02:25:00.328Z · user

问题：第六轮日志和截图已保存，压缩帧缓冲错误已消失。手机重启后又被电脑识别成 `???????????? fastboot`，无法寻址。请在你的终端执行 `fastboot -s [DEVICE_SERIAL] reboot`；若找不到设备，就松开音量键，只长按电源键回安卓，完成后告知。
回答：最近一直在活跃更新迭代，具体见 Github 仓库 https://github.com/iola1999/hackios-redmi-k90-annibale，能从别人项目看到蛛丝马迹吗？

## 2026-12-11T02:25:06.391Z · assistant

可以。我会对照这个仓库的近期提交、启动参数和图形驱动实现，重点找与当前“BGRA 换帧成功，但没有界面证据”相关的改动，同时核对它与小米 15 Pro 的硬件差异。

## 2026-12-11T02:29:49.526Z · assistant

找到了两条直接相关的线索：上游已实现“4 MiB 引导盘＋UFS 按需读取系统卷”，正好对应你希望省掉整镜像预加载的需求；另有 12 月 11 日的记录解释了 loader 启动后插线可能无法枚举的问题。

但它的按需读取依赖独立的 `darwin` 分区。我们需要把现有 DSU 的 extent 映射接到块读取层，才能复用这条启动路径，不能直接照搬它的分区部署。

## 2026-12-11T02:30:59.090Z · assistant

手机已重新回到安卓，B 槽和 root 都正常。上游已有直接录制 IOSurface 内容的接口，我准备沿用第六轮配置，加一轮限时录帧测试；这样能看到送去显示的原始画面，区分系统仍停在苹果标志，还是画面被控制台覆盖。

## 2026-12-11T02:33:12.820Z · assistant

第七轮录帧测试已启动。另外，上游最近的 GPU 地址空间修复主要针对游戏场景；目前还没有证据表明它能解决本机首屏问题。我先保留这轮可对照的基线，用录帧结果确定下一步。

## 2026-12-11T02:36:04.339Z · assistant

录帧结果已拿到：10 帧都是正常绘制的苹果标志，日志也一直显示“没有明确的屏幕所有者”。这说明当前确实仍停在启动画面。接下来可以沿用上游的 X3 排查方法，追踪 SpringBoard 为什么没有请求撤下这个画面。

## 2026-12-11T02:37:38.655Z · user

问题：第七轮已保存日志和 10 帧原始画面，确认系统仍在显示苹果启动画面。手机已接受重启命令，但电脑又显示问号 FASTBOOT 序列号。请在你的终端执行 `fastboot -s [DEVICE_SERIAL] reboot`，或松开音量键后长按电源回安卓，完成后告知。
回答：完成

## 2026-12-11T02:38:22.762Z · assistant

已确认手机回到安卓 B 槽、启动完成，但这次 `su` 不可用。上游对照和新测试已把问题收窄到 SpringBoard 的启动完成及屏幕接管过程；目前还不能确定它在等待哪个服务。我会把这个结论、录帧和后续取证点整理到报告里。

## 2026-12-11T02:38:53.689Z · assistant

有，而且已经用上游的方法拿到了更明确的证据：

- **省内存有现成方向**：上游用约 4 MiB 引导盘，再从 UFS 按需读取系统。我们需要接入现有 DSU 的 extent 映射，目前还没实现。
- **图形已前进一关**：压缩帧缓冲错误已解决，BGRA 换帧和 GPU 提交成功。
- **白苹果的范围缩小了**：新抓到的 10 帧都是正常苹果标志；日志持续显示没有屏幕所有者。下一步应查 SpringBoard 为什么没有完成屏幕接管、撤下启动画面。

[上游对照与后续定位报告](</[USER_HOME]/Documents/Codex/2026-12-10/https-github-com-to-mid-haotian/outputs/20261211-gpu-test/上游对照与下一步.md>)

手机已恢复安卓 B 槽；当前检测到 `su` 不可用。

## 2026-12-11T02:40:43.585Z · user

有root了

## 2026-12-11T02:40:50.152Z · assistant

我先核对 root 和设备状态，然后继续查 SpringBoard 没有接管屏幕的原因。这轮先补齐日志和线程取证。

## 2026-12-11T02:44:16.626Z · assistant

已找到一个取证缺口：backboardd 开启了详细活动日志，SpringBoard 没开。内核也已有线程栈采集接口。我会在临时 helper 中打开 SpringBoard 日志，并加一个限时采集程序，在启动后分三次记录它的等待位置。

## 2026-12-11T02:45:46.847Z · user

问题：当前手机已回安卓 B 槽，但 ADB 的 `shell` 仍提示 `su: inaccessible or not found`。请在 KernelSU 中确认已给“Shell／ADB shell（UID 2000）”超级用户权限，完成后告知；我先继续准备不依赖安卓 root 的临时诊断包。
回答：有root了

## 2026-12-11T02:47:43.644Z · assistant

## Goal, authorization, constraints

- Project: `https://github.com/to-mid/haotian-ios26-port`.
- Target Xiaomi 15 Pro **haotian / SM8750**, serial **[DEVICE_SERIAL]**.
- Fix persistent white Apple boot; eventually use **DSU demand reads** instead of loading ~11 GB image into RAM.
- User authorizes root extraction, remote builds, temporary boot tests. Continue autonomously; no subagents.
- **Never flash, repartition, switch slots, modify/enable/wipe DSU.** Keep Android B intact.
- Huawei **3VZYD25325200214** also connected: never target it.
- Local disk scarce (~11 GB free). Build remotely; no system image download.
- Chinese communication, concise updates at meaningful progress and at least every ~60 seconds during work.
- Current date **2026-12-11**, Asia/Shanghai.
- Workspace `[USER_HOME]\Documents\Codex\2026-12-10\https-github-com-to-mid-haotian`.
- User-facing deliverables under `outputs/` only.

## Access / scripts

- Python `[USER_HOME]\AppData\Local\Programs\Python\Python310\python.exe`
- ADB/fastboot `C:\platform-tools\adb.exe`, `C:\platform-tools\fastboot.exe`.
- OEM serial **[DEVICE_SERIAL]**, temporary loader **xnuloader**.
- SSH via Paramiko: `[LAN_IP]`, user `tomid`, password `[REDACTED_CREDENTIAL]`.
- `work/remote_diag.py 'REMOTE COMMAND'` (45-second SSH command timeout).
- Set `$env:PYTHONIOENCODING='utf-8'`; remove `SSLKEYLOGFILE` from Python environment.
- Tool calls are available through `functions.exec` → `tools.exec_command`, `tools.apply_patch`, etc. Parallel independent reads with Promise.allSettled.
- Previously applied skills: brainstorming, writing-plans, Code. No need to announce again.
- Repeatedly after loader reboot, host sees **`???????????? fastboot`**, cannot address device. User can reboot with own terminal `fastboot -s [DEVICE_SERIAL] reboot`, or power button. Ask only when software recovery failed.
- Root often disappears after reboot. **Latest root check is successful** (see device state).

## Immediate state / next action

**Phone currently in normal Android B, boot complete, root verified. No eighth boot yet.**

Last commands:
```
adb -s [DEVICE_SERIAL] shell 'su -c id; getprop sys.boot_completed; getprop ro.boot.slot_suffix'
uid=0(root) gid=0(root) groups=0(root) context=u:r:ksu:s0
1
_b
```
User just restored root after async request. That request is answered; do not ask again.

**Eighth diagnostic payload has been built, signed, statically checked and downloaded.** Next:
1. Temporary boot with `work/xpc_test_device.py boot diagnostic`.
2. Then `... load diagnostic`, `... run diagnostic`.
3. Wait ~95 sec, `... collect diagnostic`, fetch `oem recording` and screenshot.
4. Inspect **SpringBoard activity logs + bootdiag timed thread backtraces**.
5. Preserve evidence remotely, recover Android, verify B/root.

Last commentary:
> 已找到一个取证缺口：backboardd 开启了详细活动日志，SpringBoard 没开。内核也已有线程栈采集接口。我会在临时 helper 中打开 SpringBoard 日志，并加一个限时采集程序，在启动后分三次记录它的等待位置。

## Established boot progress

Tests:
1. Remove helper XPC bind + CPU overrides → USB wedge.
2. Remove bind, original CPU → launchd loader panic Unable to find AMFI.
3. Original helper + **`launchd_unsecure_cache=1`** → early boot, SpringBoard/backboardd start, Metal fails.
4. Add **`metal=1`** → AnnibaleMetal loads, missing GPU service / AIR library.
5. Add built AIR library + phone zap firmware + GPU args → **23 GPU stages successful**, PAS13 zap success, AnnibaleGPU registered; actual shaders compiled/submissions completed. Blocked compressed **`&BGA`** framebuffer vs supported BGRA.
6. Disable CoreAnimation compression via preferences → **BGRA IOSurfaces and 8 swaps succeeded**, no compression allocation errors. Return screenshot still debug console.
7. Add source IOSurface recording → **10 captured frames are clean white Apple on black**, confirming real startup overlay persists. **Not just debug console obscuring desktop.**
   - backboardd logs **`updateOverlay: No explicit screen owner`**.
   - SpringBoard started and at least one GPU submission completed.
   - backboardd told SpringBoard `can start immediately (alternate:NO blocked:NO)`.
   - No observed overlay dismissal / screen-owner handoff.
   - Need diagnose SpringBoard startup readiness rather than blindly update GPU drivers.

`launchd_unsecure_cache=1` is experimental reduced launchd cache, **not AMFI repair**.

## Sixth helper / compression fix (keep)

Remote `/home/tomid/haotian-tests/20261211-linear/helper/`
- Preferences under `var/mobile/Library/Preferences/`:
  - `com.apple.coreanimation.plist`: keep `CAEnableMedina=False`; add:
    - `CAEnableIOSurfaceCompression=False`
    - `CAEnableFramebufferCompression=False`
  - `com.apple.backboardd.plist`: same two false keys.
  - `com.apple.springboard.plist`: same two keys plus original preferences.
- New backboardd preference seeded via `etc/var.skel`, uid/gid501 mode644.
- QuartzCore actual reads use **`kCFPreferencesCurrentApplication`**, so per-process prefs matter.
- Binary/code inspection:
  - Key CFStrings `0x1ee9a4100`, `0x1ee9a4120`.
  - read refs `0x18401fe04`, `0x18418a254`.
  - domain indirect `0x1e5d16c48` → `0x1e61d8348` → `0x1ee939fc0`; string pointer at +16 decodes **kCFPreferencesCurrentApplication**.
- APFS helper readback checked; unrelated baseline files unchanged.

## Eighth diagnostic payload — ready

Remote directory:
`/home/tomid/haotian-tests/20261211-linear/diagnostic/`

Local:
- `work/bootdiag.c`
- `work/prepare_diagnostic_payload.py`
- `work/xpc-test/run-payload-diagnostic.bin`
- `work/xpc-test/diagnostic-payload.json`
- manifest copied `outputs/20261211-gpu-test/diagnostic-payload.json`.

Payload:
- **27859280 bytes**
- SHA256 **`ef5c39ca478511f4156efd4534907f97c95cbaf29fbba8f87f7d0c2c21141ae5`**
- Kernel unchanged, **21452728 bytes**, SHA
  **`290974c709d1f5cca900b278b9c531bc193a6f612d70839f4888180d356faaf6`**.
- Helper **6406144 bytes**, SHA
  **`891917af0fcb005bfb652764a4bd18d1d35e742df0ca784b9b172b828e8d0880`**.
- Cmdline:
```
loader_return_after=90 epoch=1796957125 -v launchd_unsecure_cache=1 metal=1
adreno8=23 adreno8_keep=1 adreno8_return=0 adreno8_speed=3
adreno8_secure_preflight=4 adreno8_pause=0 adreno8_fine=0 adreno8_watch=0
rec_secs=60 rec_mb=16 rec_scanout=0 rec_ring=1
```
- memsize remains `2ce000000`; loader adds cpus1/rootdevmd0/autounlock1 as before.
- Changes from sixth helper only:
  1. `LaunchDaemons/com.apple.SpringBoard.plist`: add environment **`OS_ACTIVITY_DT_MODE=YES`**. stdout/stderr already `/dev/console`. Backboardd already had this env, SpringBoard did not.
  2. New `LaunchDaemons/com.annibale.bootdiag.plist`: root, RunAtLoad, KeepAlive false, program `/annibale/bin/bootdiag`, console output.
  3. New signed arm64e `bin/bootdiag`.
  4. `rec_ring=1` retains last frames in 16 MiB buffer instead of stopping full.

**bootdiag**:
- Prints process list and dumps threads of **SpringBoard, backboardd, runningboardd** at **20,40,60 seconds after its own launch**, then exits.
- Uses `proc_listpids`, `proc_name`, **`sysctlbyname("kern.annibale.thread_dump",..., &pid,...)`**.
- Does not write storage or change target state.
- Compiled `clang-21 -target arm64e-apple-ios26.0`, SDK16.5, actual Theos linker, `-Wall -Wextra -Werror -O1`.
- Signed using real ldid; independent Mach-O signature page digest verification succeeded.
- Binary SHA **`411276ec0bba4143daa2e4bb7a5bacdba0911ac80f69e5fff3c51ade145d90fa`**.
- All changed files read back from generated APFS; unchanged baseline files compared bytewise.

**Kernel thread dump output**:
- BSD interface source `/home/tomid/kxnu/xnu/files/bsd/dev/annibale/annibale_threads.c`.
- Actual dumper `/home/tomid/kxnu/xnu/files/osfmk/kern/annibale_threads.c`.
- Emits:
```
tl: td pid PID threads N
tl: td PID slide 0x...
tl: td PID exec 0x... EXECNAME
tl: td PID tid TID state ... wait ... pri ... pc 0x...
tl: td PID tid TID bt... ADDRESSES...
```
- Shared cache slide and exec base allow symbolication with remote dyld tools.

## Seventh test results / artifacts

Remote `/home/tomid/haotian-tests/20261211-linear/attempt-07-capture/`
Local `work/xpc-test/attempt-07-capture/`
Deliverables `outputs/20261211-gpu-test/attempt-07-capture/`

- Full log **402794 bytes**, loader `returned 402794 0`.
- Recording **15350512 bytes**, magic **RWREC003**.
- 480×1066, **10 frames**, first kernel time105.8185s, last133.418s.
- All frames show proper white Apple; buffer filled after~27.6 sec, **not full90sec recording**.
- `recording-frames.json`, `frame-000.png`…`frame-009.png`, `frames-contact.png`.
- `screen.png` debug console after return.
- Source logs and binary recording uploaded, SHA readback verified.
- Contact image/manifest also uploaded.
- Phone subsequently restored Android B/root, latest root success noted above.

Recording format:
```
bytes0..7 RWREC003
u32 width,height,frames,oldest at8
u64 began_ns at24
then for each frame: u64 relative_ns + width*height*3 RGB bytes
```
Ring recordings reorder frames by `oldest`.
`work/inspect_capture.py` parses seventh recording; adapt for eighth, including ring order.
- `rec_scanout=0`: source IOSurface in single-layer path.
- `rec_scanout=1`: actual scanout.
- `oem recording`, then `get_staged .../recording.bin` fetches after return.

## Test / preservation / recovery helpers

`work/xpc_test_device.py` now supports profiles:
`cache`, `metal`, `gpu`, `linear`, `capture`, **`diagnostic`**.
- diagnostic output **`work/xpc-test/attempt-08-diagnostic/`**
- Expected hash read from manifest.
- phases `boot`, `bootloader`, `attach`, `load`, `run`, `collect`.
- `boot`: validates haotian, adb reboot bootloader, waits target; boots temporary `Mu-haotian-dsu.img`, validates xnuloader.
- `load`: stage payload, read-only DSU report, `oem dsu load 29440f000`.
- `collect`: get result, loader log, parse full-log physical address/length, stage and retrieve (max4MiB).

`work/recover_android.py` supports **`08`** now.
- `python work/recover_android.py 08`
- bounded loader reboot + OEM reboot if serial valid.
- At timeout ask user recovery; saves `attempt-08-recovery.json` under `outputs/20261211-gpu-test`.

Preservation templates:
- `work/preserve_capture_result.py` currently seventh; adapt attempt name to08 and remote dir to diagnostic.
- Copies logs/PNG, uploads **all files in attempt source**, streams SHA readback.
- `work/preserve_linear_result.py`, `preserve_gpu_result.py`.
- `work/verify_android_recovery.py` old output dir; prefer own dated result JSON.
- `work/preserve_final_report.py`: saves recovery JSON, updates reports, remote uploads.

No eighth test has been launched yet, only build and profile edits.

## Upstream research (user explicitly requested)

User pointed to `https://github.com/iola1999/hackios-redmi-k90-annibale`.
Fetched small files via GitHub API from remote, not full clone/large images.

- Latest top commit verified **`ea6ebbd7d48921332fd9d54afdd2c2aa77242c7f`**
  UTC2026-12-10 18:51:21 / Shanghai **Dec11 02:51:21**.
- Latest kernel k90-port **`f29b7683`**.
- Remote local snapshots:
  - `/home/tomid/k90top`:892d1324 (Dec8)
  - `/home/tomid/kxnu`:3a77e8eb (Dec6)
  - `/home/tomid/userland`:15a40ad2 (Dec8).
- Do not blindly update or use K90 board config.

Local fetched docs:
`work/docs/upstream-20261211/`
- README.md
- AGENTS.md (reference from upstream, don’t apply K90 flashing/slot directions to this task!)
- `docs__analysis__rootfs-strategy.md`
- `docs__analysis__2026-12-11-usb-hotplug-after-boot.md`
- `docs__analysis__2026-12-01-rca-x3-backboardd-boot-wait.md`
- `docs__analysis__boot-args.md`
- `docs__backlog__graphics.md`
- `docs__analysis__2026-10-31-every-boot-is-first-boot.md`
- `tools__k90auto__boot_profile.py`
- `tools__device_boot_common.py`
- tree.json, commits.txt, kernel-commits.txt.

Key findings:
1. **UFS demand reading exists upstream**: 4MiB flashboot md0 →stage0→md1 helper→readonly `/dev/ufs_darwin`→switchroot. Independent darwin/darwin_var partitions, **cannot directly reuse deployment here**. Must adapt DSU readonly extent device, ephemeral data first.
2. USB P25: UsbConfigDxe100ms EFI timer detects cable; loader masking interrupts stops detection. Cable attached after kernel boot may never enumerate. Not fixed upstream. Explains some loader disconnects, **not proven cause of Windows OEM question-mark serial**.
3. X3 overlay: SpringBoard UIApplicationDidFinishLaunchingNotification + first CA commit →FBSystemShell.readyForInteraction state2→backboardd dismisses Apple. Investigate this chain.
4. Recent kernel218e9383 VA/KVA widening/island readback/PVRTC fixes address later rendering/game issues, no evidence hits this boot.
5. K90 boot_profile contains gpu_coherent1,120Hz,1206×2622, board WiFi BDF, ufs_write1; **don’t copy wholesale**. Haotian physical1440×3200.
6. Current source `inject_sb26.c` comments explain overlay handshake and idle hold. Original injected library `/lib/libannibale-sb26.dylib`190896bytes. Existing inject.conf:
```
/annibale/lib/libannibale-sb26.dylib SpringBoard PosterBoard MercuryPosterExtension WidgetRenderer_Default SharingUIService Preferences lsd wifid
```
7. Existing `/annibale/bin/annsh` daemon accepts `kern.annibale.cmd` mailbox, supports ps, threads PID, dump PID, etc. Kernel USB not reliably available while running, hence autonomous bootdiag.

Dyld cache analysis:
- Cache remote `/home/tomid/userland/ios26/23G90__iPhone18,3/`.
- Tool `/home/tomid/kxnu/tools/dsc/dsc.py`
- Python with capstone:
  `/home/tomid/haotian-tests/20261210-air-arm64e/venv/bin/python`
- Supports map, image, disasm, refs, exports.
- `cache.py`: Cache.read/u64/decode.
- Don’t download giant cache.

## DSU facts / implementation still outstanding

- Metadata `/metadata/gsi/dsu/dsu/lp_metadata`38136bytes; earlier reread equals `work/phone-evidence/lp_metadata.bin`.
- system_gsi16GiB,1089extents; userdata_gsi2GiB,315extents.
- Actual APFS system length **11077218304 =0x29440f000**.
- Current loader **whole image read to RAM**,~4s.
- Existing DSU code `/home/tomid/kxnu/xnuloader/loader_06_usb_entry.inc`:
  - extents relative to userdata,512-byte sectors.
  - `oem dsu` read-only; `load` preloads; **never call patch**.
- Existing UFS read layer `/home/tomid/kxnu/xnu/files/bsd/dev/annibale/annibale_ufs_rw.inc`:
  `ufs_read_native`→ufshc_read; fallback loader mailbox.
- Device registration in annibale_ufs.c currently GPT contiguous partitions.
- Needed: readonly logical DSU block mapping, validate extents/cross-boundary random reads; small flashboot switchroot; keep ephemeral data until separately authorized.
- Do not create independent darwin partitions.

## Build/firmware baselines

Loader local `work/xpc-test/Mu-haotian-dsu.img`,2367488bytes, SHA
`a179e659bd9f149a056d2bd6a168f6b896aa9717c412aa9cfd0cc292599b710f`.
Version3a77e8eb653c-dirty.

AIR remote `/home/tomid/haotian-tests/20261210-air-arm64e/`:
- Final lib14035936bytes SHA
`3e6116e525f474643b7a9c360fce51e346dca11ea2d6bd43c3fc13aa4ec1371c`.
- Runtime confirmed fifth+.
- Real ldid `.../ldid`.
- Linker `.../toolchain/linux/iphone/bin/ld`.
- SDK `/home/tomid/build/hackios-raphael/out/theos-sdks/iPhoneOS16.5.sdk`.
- `codesign` elsewhere are no-op shims. Use ldid and independent verification.

Phone zap:
`/odm/firmware/gen80000_zap.mbn`,12088bytes, SHA
`e88906693d8f8663789d66e35bc67cbfc2df2571657b8cabec25dbc73e0d5160`.
Only zap replaced; original tested GMU/SQE/AQE kept.
GPU reserved memory base0x9b09a000 size8192 verified DT.
GPU speed3 caps342MHz; captured runs mostly160MHz.
**Full reboot before GPU reuse** (done since seventh).

## Deliverables / reports

`outputs/20261211-gpu-test/`
- **`上游对照与下一步.md`**: pinned upstream sources, findings, next steps.
- **`启动进展.md`**: fifth→seventh progress.
- `attempt-07-android-confirmed.json`: last prior recovery (su unavailable then; **latest root check now successful**, update later).
- manifests, helper verification,firmware extraction.
- attempt05,06,07 logs/screens.
- Reports backed up remote `/home/tomid/haotian-tests/20261211-linear/`.

## Next-step detail

1. Proceed eighth temporary boot now that root/AndroidB confirmed.
2. Watch serial-specific boot commands; if reboot bootloader not enumerating, bounded timeout then user cable/recovery prompt.
3. Capture log/recording/screenshot after90 sec, preserve before reboot.
4. Find:
   - `bootdiag: started/snapshot/dump/finished`
   - `tl: td ...` main-thread backtrace at3times
   - SpringBoard activity logs (`OS_ACTIVITY_DT_MODE=YES`)
   - DidFinishLaunching / FBSystemShell / screen owner / overlay dismiss.
5. Symbolicate saved user PCs using dump slide+exec base, remote dsc/source binaries.
6. Fix only evidence-backed blocking service/resource; don’t bypass readiness or fake desktop.
7. RecoverAndroid and confirm state after test; update reports.

## 2026-12-11T02:47:49.342Z · assistant

我继续第八轮临时启动诊断，先确认 ADB、root 和 B 槽状态，再采集 SpringBoard 卡住时的线程栈。编译仍放在远端，本地只保留诊断包和日志。

## 2026-12-11T02:49:06.111Z · assistant

已确认 root 正常、当前为 B 槽，临时 loader 和诊断包也已加载。这一轮会自动记录三次线程栈，用来定位 SpringBoard 没有完成启动交接的原因。

## 2026-12-11T02:50:09.184Z · assistant

诊断内核已启动，正在等待自动返回 loader 后取回日志。前一轮已确认运行中的画面确实停在白苹果，这次重点检查 SpringBoard 的启动日志和等待位置。

## 2026-12-11T02:51:29.725Z · assistant

第八轮日志和录帧已取回，仍未出现屏幕接管。新增采样程序没有运行，SpringBoard 的详细日志也未生效；我正在检查启动服务缓存，确认诊断配置为何没被采用。

## 2026-12-11T02:52:35.624Z · assistant

已找到原因：iOS 26 的 launchd 从 `xpc/launchd.plist` 缓存读取服务配置。我只改了独立 plist，漏了同步缓存，所以第八轮没有采到线程栈。日志已在远端备份并校验，接下来修正诊断包。手机重启后，电脑又读到了问号 FASTBOOT 序列号。

## 2026-12-11T02:54:24.314Z · assistant

已检测到手机回到 Android B，启动完成；当前 ADB 的 `su` 又不可用。下一轮临时启动不依赖安卓 root，我会用已同步缓存的修正版继续采集线程栈。

## 2026-12-11T02:55:52.752Z · assistant

修正版已完成缓存校验，可以测试。刚才手机的 ADB／FASTBOOT 连接状态反复变化，第九轮尚未加载；我先确认设备稳定在 FASTBOOT，避免与手动恢复操作重叠。

## 2026-12-11T02:56:11.819Z · user

问题：第八轮证据已保存，但当前电脑显示 `???????????? fastboot`，无法发送重启。请在你的终端执行 `fastboot -s [DEVICE_SERIAL] reboot`，或松开音量键后长按电源回安卓；完成后告知。我会继续修正诊断缓存。
回答：adb reboot bootloader才是进fastboot吧

## 2026-12-11T02:56:20.259Z · assistant

对，`adb reboot bootloader` 是从安卓进入 FASTBOOT；我之前给的 `fastboot reboot` 是让测试后的手机回安卓。当前已识别到 `[DEVICE_SERIAL] fastboot`，正在临时启动修正包。

## 2026-12-11T02:58:03.801Z · assistant

第九轮已开始运行。这次已把 SpringBoard 日志开关和采样程序写入实际使用的 launchd 缓存；返回后会先确认采样成功，再分析等待位置。

## 2026-12-11T03:00:51.896Z · assistant

第九轮确认缓存已生效，但新采样程序被 launchd 判为“非平台二进制”，触发了 panic，仍未采到线程栈。这是诊断包的签名问题；我会按当前内核的校验逻辑修正，并先验证签名标志。证据已保存，手机正在恢复。

## 2026-12-11T03:02:50.249Z · assistant

已确认签名差异：新程序的 CodeDirectory flags 是 `0x0`，现有辅助程序是 `0x2`（ad hoc），当前内核靠这个标志赋予平台身份。修正版已显式加入该标志，并校验全部代码页摘要。下一轮包已准备好，无需重新 root。

## 2026-12-11T03:03:19.255Z · user

问题：第九轮已收尾，当前又是问号 FASTBOOT，电脑无法寻址。请先执行 `fastboot -s [DEVICE_SERIAL] reboot` 回安卓（找不到设备则长按电源），再执行 `adb -s [DEVICE_SERIAL] reboot bootloader` 进入新的 FASTBOOT。看到正常的 `[DEVICE_SERIAL] fastboot` 后告知；新诊断包已修好，无需重新 root。
回答：重新进fastbooot了

## 2026-12-11T03:03:25.848Z · assistant

我先确认 FASTBOOT 序列号，然后启动已修正缓存和签名的第十轮诊断包。

## 2026-12-11T03:05:49.960Z · user

现在启动依旧要加进内存吗？还是直接从oem启动？

## 2026-12-11T03:05:57.984Z · assistant

现在仍会把约 **11.08 GB 的 DSU 系统镜像整份读入手机 RAM**。流程是临时启动 loader，再用 `oem dsu load` 加载镜像，最后 `oem run` 启动内核；OEM 命令是控制入口，并不代表按需从存储读取。

DSU 按需读取还没实现。当前这一轮先定位白苹果的阻塞点，之后再改读取路径，才能省掉整份镜像的 RAM 占用。

## 2026-12-11T03:07:17.317Z · assistant

这次成功采到了线程栈，没有再因诊断程序 panic。SpringBoard 在 20 秒采样时等待 LaunchServices 锁，40 秒时已继续执行，转而在 SystemStatus 初始化中同步等待 XPC 回复。我会沿这次等待查对应服务，确认它是否是后续阻塞点。

## 2026-12-11T03:09:29.063Z · assistant

还不能把 SystemStatus 的等待认定为死锁：20 秒时的 LaunchServices 等待在 40 秒前已经解除，说明首次启动仍在推进。本轮在第三次采样前就返回了 loader。我会准备一个 180 秒的限时版本，继续观察它能否完成初始化，再决定是否需要改服务配置。

## 2026-12-11T03:12:03.859Z · assistant

目前仍把约 **11.08 GB 的 DSU 系统镜像整份加载到手机 RAM**，尚未实现按需读取；`oem run` 只是启动入口。

第十轮已取得线程栈：SpringBoard 正在初始化并同步等待 XPC 回复，白苹果尚未解决。180 秒观察包已备好，等你重新进入正常 FASTBOOT 后继续，无需重新 root。

## 2026-12-11T03:12:30.331Z · user

重新进入了

## 2026-12-11T03:12:40.090Z · assistant

我先确认 FASTBOOT 序列号，再临时启动 180 秒诊断包，观察 SpringBoard 是否继续推进初始化。

## 2026-12-11T03:14:18.527Z · assistant

第十一轮已启动，当前仍是 B 槽。这次只把观察窗口延长到 180 秒，内核、helper 和 GPU 配置保持一致，用来区分首次初始化较慢和持续阻塞。

## 2026-12-11T03:16:06.510Z · assistant

180 秒测试仍在运行。同时已用远端符号表确认上一轮的具体调用：SpringBoard 在初始化状态栏时，经电话状态提供器进入 SystemStatus 的同步 XPC 调用。稍后会对照 60 秒采样，看这次等待是否也能解除。

## 2026-12-11T03:18:16.397Z · assistant

180 秒后仍未进入桌面。40 秒和 60 秒采样中，SpringBoard 主线程都停在状态栏初始化的同一条同步 XPC 调用链上，已有重复证据。我继续查这条调用依赖的服务配置，避免仅凭报错去增删服务。

## 2026-12-11T03:24:54.726Z · assistant

## Goal / constraints

- Fix white Apple boot for Xiaomi 15 Pro **haotian / SM8750**, serial **[DEVICE_SERIAL]**, repo `https://github.com/to-mid/haotian-ios26-port`.
- Eventually implement **DSU demand reads** instead of preloading the entire **11,077,218,304-byte (~11.08 GB)** system image to RAM. **Still preloads currently.** `oem run` is only the control/start entry.
- User authorizes root extraction, remote builds, temporary boot testing. Continue autonomously; **no subagents**.
- **Never flash, repartition, switch slots, enable/modify/wipe DSU.** Keep Android B intact.
- Huawei **3VZYD25325200214** also connected: never target.
- Local storage scarce, now ~9.8 GB free. Build remotely, no system/cache image downloads.
- Chinese concise updates about every 60 sec during work.
- Date **2026-12-11**, Asia/Shanghai.
- Workspace `[USER_HOME]\Documents\Codex\2026-12-10\https-github-com-to-mid-haotian`; user-facing files only `outputs/`.
- Skills previously applied: brainstorming, writing-plans, Code.
- Important repeated issue: after loader reboot, host reads **`???????????? fastboot`** and cannot address phone. User must manually recover. Both `-s [DEVICE_SERIAL]` and literal question-mark serial fail. Avoid unbounded fastboot commands.

## Access / tools / scripts

- Python `[USER_HOME]\AppData\Local\Programs\Python\Python310\python.exe`.
- ADB/fastboot `C:\platform-tools\adb.exe`, `fastboot.exe`.
- SSH Paramiko `[LAN_IP]`, user **tomid**, password **[REDACTED_CREDENTIAL]**.
- `work/remote_diag.py 'REMOTE COMMAND'` executes remotely, 45-sec timeout.
- Set `$env:PYTHONIOENCODING='utf-8'`; remove `SSLKEYLOGFILE` from Python env.
- Tool access through `functions.exec` → `tools.exec_command`, `tools.apply_patch`, etc.
- Occasional PowerShell pipe/redirection errors (“Access to ... dotnet pipe denied”): rerun without pipe/redirection.
- Existing temporary loader `work/xpc-test/Mu-haotian-dsu.img`, SHA `a179e659bd9f149a056d2bd6a168f6b896aa9717c412aa9cfd0cc292599b710f`, 2367488 bytes.
- `work/xpc_test_device.py PHASE PROFILE` phases `boot` (from Android), `bootloader` (already FASTBOOT), `load`, `run`, `collect`.
  - Profiles through **diagnostic-long** (attempt11).
  - Validates target/product, uses serial-targeted commands, no flash.
  - `load`: stage kernel/helper payload, readonly DSU report and full `oem dsu load 29440f000`.
  - `collect`: result, loader log, full kernel log via physical staging.
- `work/recover_android.py 11` bounded loader reboot, then OEM reboot only with valid serial; supports attempts04–11.
- Companion attempt11 scripts:
  - `collect_diagnostic_long_extras.py`: fetch recording and screenshot.
  - `preserve_diagnostic_long_result.py`: copies local outputs and uploads raw evidence remotely, SHA readback.
  - `inspect_diagnostic_long.py`: decode RWREC003 ring, reorder by oldest, export frames/contact.
  - `symbolicate_long_bootdiag.py`: maps main-thread frames to cache/export/function start/**actual local symbols**.
- Do not rerun preservation after analysis without considering it copies source into outputs; generally safe but redundant.

## Current phone state / pending user input

**Attempt11 completed, evidence saved. Loader accepted reboot; phone again shows question-mark FASTBOOT from this host. Android recovery NOT confirmed.**

Pending async question already sent:
> 第十一轮的三次线程栈和录帧已保存，手机已接受重启命令，但电脑又显示问号 FASTBOOT。请执行 `fastboot -s [DEVICE_SERIAL] reboot` 回安卓；若找不到设备，则松开音量键后长按电源。此次先停在安卓即可，我继续分析 SystemStatus 调用链。

No reply yet. **Do not reboot/start next test until recovery state known.** User explicitly told to stay Android; next test not prepared yet.

Most recent user task before compaction: “重新进入了” → performed attempt11. Latest user request is compaction only.

## Established boot progress

- Test3 `launchd_unsecure_cache=1` got launchd/SpringBoard/backboardd started; experimental minimal unsigned launchd cache, not AMFI repair.
- Test4 `metal=1` loaded AnnibaleMetal.
- Test5 correct AIR library + phone zap + GPU args: all23 GPU stages, secure zap, shaders and actual submissions succeeded.
- Test6 disabled CA compression in per-app prefs (coreanimation, backboardd, springboard): BGRA surfaces/swaps worked, compressed `&BGA` errors gone.
- Test7 actual IOSurface recording: white Apple, not merely debug console obscuring desktop. No screen owner/overlay dismissal.
- Tests8–10 diagnostic enablement:
  - Attempt8 edited LaunchDaemons plists but forgot launchd cache. Diagnostic didn’t run.
  - Attempt9 synchronized `xpc/launchd.plist`; diagnostic executable triggered **non-platform binary panic**.
  - `ldid -S` generated CodeDirectory flags0; existing annsh has flags2. Kernel `kern_minimac.c` grants platform when **CS_ADHOC (2)**.
  - Fixed with **`ldid -S -Cadhoc`**, independently checked all CodeDirectory page hashes, flags2, APFS readback.
  - Attempt10 successful diagnostic, no panic: 20/40-sec samples. 60-sec sample missed because overall90-sec return.
- **Attempt11** extends only `loader_return_after=180`, `rec_secs=150`. Kernel/helper unchanged. Successful 20/40/60-sec samples, diagnostic finished. Still white Apple/no desktop.

## Attempt11 results — important new evidence

Paths:
- Local raw `work/xpc-test/attempt-11-diagnostic-long/`.
- Deliverables `outputs/20261211-gpu-test/attempt-11-diagnostic-long/`.
- Remote `/home/tomid/haotian-tests/20261211-linear/attempt-11-diagnostic-long/`.
- Full log **635246 bytes**, loader `returned 635246 0`.
- Recording **15350512 bytes**, RWREC003, 480×1066,10 frames, oldest3.
- Ring frames kernel time **169.051–169.886 sec**, all white Apple. Recording only captures swaps/retained frames, NOT full180-sec continuous evidence.
- All raw source evidence preserved remotely with SHA readback (confirmed).
- `main-threads.txt` with full symbolication generated locally; **not yet uploaded after final symbolication correction**.
- Actual local symbols available remotely (see next section).

**SpringBoard PID28, main TID221, slide `0x92b4000`, exec base `0x100644000`? Check main-threads.txt for exact exec base; do not assume.**
- 20-sec sample: earlier startup/XPC activity; unlike attempt10 not necessarily same LaunchServices lock. Read file.
- **40 and60-sec samples have same main-thread stack**, synchronous XPC wait:
```
mach_msg2_trap
dispatch_mach_send_and_wait_for_reply
xpc_connection_send_message_with_reply_sync
Foundation NSXPC
-[STStatusDomainPublisherXPCServerHandle
 _internalQueue_publishDiffToServer:forDomain:withChangeContext:
 replacingData:discardingOnExit:reply:] +0x170
...
-[STStatusDomainPublisher updateDataWithBlock:]
-[STTelephonyStatusDomainDataProvider _updateDataForSlot:] +0x284
-[STTelephonyStatusDomainDataProvider initWithServerHandle:stateProvider:] +0x98
-[SBStatusBarStateAggregator
 initWithMainDisplayWindowScene:registerForNotifications:] +0x1e8
-[SpringBoard _completeStartupAfterMainSceneConnect:] +0x1680
...
```
- Exact unslid code addresses:
  - `0x1de424e28` publisher method entry, return `0x1de424f98`.
  - Called selector at `0x1de4968a0`: **`publishedDataForDomain:`**, selref `0x1e7ad8a10` → string `0x1fa437646`.
  - `0x1de449c58` `-[STStatusDomainPublisher _updateDataWithBlock:completion:]`
  - `0x1de449bb0` `-[STStatusDomainPublisher updateDataWithBlock:]`
  - `0x277a1785c` `_updateDataForSlot:`
  - `0x277a177a4` provider init.
  - `0x224b95b00` status aggregator init.
  - `0x2244734e8` SpringBoard `_completeStartupAfterMainSceneConnect:`.
  - `_STDefaultStatusDomainPublisherServerHandle` export **`0x1de4658ac`** → class message stub `0x1de497ce0`.
- backboardd/runningboardd main threads in normal run loops.
- Cannot conclude exact root cause yet. Repeated wait narrows it to SystemStatus startup, no evidence justifies skipping readiness/faking status.
- Latest SpringBoard main logs around simulated `2018-12-31 00:02:55` enumerate/ingest applications; last main log `Subscribed to event Dynamic using token 0`.
- No overlay dismissal/screen ownership confirmed.

Last commentary:
> 180 秒后仍未进入桌面。40 秒和 60 秒采样中，SpringBoard 主线程都停在状态栏初始化的同一条同步 XPC 调用链上，已有重复证据。我继续查这条调用依赖的服务配置，避免仅凭报错去增删服务。

## CRITICAL newest finding / immediate next analysis

Last remote read showed **helper ALREADY HAS `com.apple.systemstatusd.plist`**, despite bootdiag process lists containing no `systemstatusd`! This is likely worth investigating first.

Full helper job list has29:
```
com.annibale.bootdiag/demo/input26/trollstore/wifi
com.apple.SpringBoard
analyticsd backboardd cfprefsd.daemon/system
containermanagerd/system diagnosticd distnoted fontservicesd fseventsd
iconservicesagent logd logd_helper lsd mobile.usermanagerd
mobilegestalt.xpc notifyd pluginkit.pkd powerd runningboardd syslogd
**com.apple.systemstatusd.plist**
wifid
```

**SpringBoard plist also declares these MachServices:**
```
com.apple.systemstatus
com.apple.systemstatus.activityattribution
com.apple.systemstatus.publisher
```
(all true). Need inspect **systemstatusd plist**, cached counterpart, ProgramArguments binary presence, conditions/Disabled/LimitLoad/session type, duplicated service ownership and launchd messages. Do NOT blindly add duplicate daemon/services.

Helper dir:
`/home/tomid/haotian-tests/20261211-linear/diagnostic-adhoc/helper`
(same helper in long payload).
Likely native system image root and SDK accessible remotely:
- `/home/tomid/userland/ios26/rootfs`? Need check actual paths from build; build.sh `$IOS/rootfs`, IOS likely `/home/tomid/userland/ios26`.
- `/home/tomid/userland/userland/root/` build output is broader.
- Apple original cache and plists available under extracted rootfs.
- `build.sh` lines388 mkjobs,474 mkcache.
- `mkjobs.py` copies jobs stock, supports --rest. It adjusts on-demand triggers.
- Readonly APFS reader `/home/tomid/userland/tools/apfs/apfs_reader.py` can check actual shipped system image program presence if rootfs uncertain.
- `com.apple.systemstatusd` may have program path under private frameworks with missing binary? Need verify.
- Potential duplicate service handoff from SpringBoard to systemstatusd is only hypothesis, not established.

## Cache / accurate symbolication — new capability

Remote split dyld cache `/home/tomid/userland/ios26/23G90__iPhone18,3/`.
- Tool `/home/tomid/kxnu/tools/dsc/dsc.py`
- Python `/home/tomid/haotian-tests/20261210-air-arm64e/venv/bin/python` includes capstone.
- Commands info/images/map/image/disasm/refs/exports/findstr/read/slots.
- `cache.py Cache.read/u64/decode(raw,address=...)`, image_of.
- **1GB `.symbols` file holds full actual local method names**; no download!
- `work/inspect_local_symbols.py` proved parsing:
  - symbols file `/.../dyld_shared_cache_arm64e.symbols`
  - header offset0x48 → localSymbolsOffset **0x4000**, size1055037720.
  - info `<6I`: nlistOffset69072, count14244603, stringsOffset227982720, stringsSize827055000, entriesOffset24, entriesCount4315.
  - entry `<QII>` = dylibOffset (relative to shared_region_start), nlistStartIndex, count.
  - nlist `<IBBHQ>`16bytes; names at localSymbolsOffset+stringsOffset+n_strx.
  - mmap remote, index only image’s entries, no full scan needed.
- `symbolicate_long_bootdiag.py` combines exports/function starts/local symbols.
  - Corrected to **only show local symbol when symbol address >= current function’s start**. Prevents misleading “nearest local” from prior unrelated function.
  - Exports still explicitly labeled “nearest export”; not actual function name.
- `main-threads.txt` corrected version exists locally; console also `work/long-symbolication-console.txt` may be empty due failed redirection—don’t rely.

## Payload hashes / signing / build

Attempt10 signed helper (also11):
- payload10 **27859280 bytes**, SHA `03f643ebd4b09466371ad063791c2c477880112c2674aabee8f1528c1cb42f78`
- kernel21452728 SHA `290974c709d1f5cca900b278b9c531bc193a6f612d70839f4888180d356faaf6`
- helper6406144 SHA `bcd620a6aa8979178bedaddea8c5d94a73858cb99df7d85d408b19e1a2fa7348`
- bootdiag SHA `e09b355ba9219cd9ef8d7c3e627cbb9079550271a213d418c0575916be2ae2e6`
- CodeDirectory flags2 verified.
Attempt11:
- **27859296 bytes**
- SHA **`56125d3295bcdd0ce3d51b4e4b869458fbcda4b8ad26ef88d372d9e8ffddc0a0`**
- local `work/xpc-test/run-payload-diagnostic-long.bin`
- manifest outputs + work.
- only cmdline changes from10: return180, rec_secs150.
```
loader_return_after=180 epoch=1796958136 -v launchd_unsecure_cache=1 metal=1
adreno8=23 adreno8_keep=1 adreno8_return=0 adreno8_speed=3
adreno8_secure_preflight=4 adreno8_pause=0 adreno8_fine=0 adreno8_watch=0
rec_secs=150 rec_mb=16 rec_scanout=0 rec_ring=1
```
- memsize `2ce000000`; loader adds cpus1/rootdevmd0/autounlock1.
- `prepare_long_diagnostic.py` creates11 from10 with strict source hash.
- Remote signed helper `/home/tomid/haotian-tests/20261211-linear/diagnostic-adhoc`.
- Other scripts `fix_diag_adhoc.py`, `fix_diagnostic_cache.py`, `prepare_diagnostic_payload.py` contain remote build/package/verification templates.
- Clang21 targetarm64e-ios26 SDK16.5 Theos linker; sign real ldid with **`-S -Cadhoc`**.
- Do not use no-op codesign shims.

## Upstream research this turn

User had pointed to K90 repo; prior summary pinned top `ea6ebbd7...`, kernel `f29b7683`.
This turn checked userland repo because SystemStatus wait:
`https://github.com/iola1999/hackios-xnu-userland`, branchk90-port.
- Current latest verified via GitHub API:
  **`ff4360323d22b10f922b494c8bfcff4fed2320bc`**, UTC **2026-12-10 10:27:21**, title “extract Mav25 baseband images from system volume at boot”.
- Local remote checkout remains **15a40ad213fa**.
- Latest relevant removed swizzles commit **15a40ad213fa**, UTC2026-12-07 21:25:25:
  - removed SystemStatus/CoreTelephony cellular result swizzles because actual CommCenter/kernel baseband bridge now provides state.
  - unrelated sapd added.
  - **Do not restore fake cellular state or apply K90 baseband firmware/config.**
- `mkjobs.py` comments:
  - stock CommCenter two plists same label, cellular with DT baseband node, noncellular without.
  - without `bb=1` noncellular mode.
  - missing CommCenter causes idle timer issues, but **not yet proof for current XPC wait**.
- `work/fetch_status_upstream.py`:
  - remote API small downloads using `contents` + base64 (raw.githubusercontent resets).
  - fetched current mkjobs/inject_sb26/inject_sb26_layers and commit15a40 diff.
  - saved console `work/status-upstream.txt`.
  - remote data `/home/tomid/haotian-tests/20261211-linear/status-upstream/`
    - commits.json
    - cellular-removal.json
    - userland__mkjobs.py
    - userland__src__inject__inject_sb26.c
    - ...layers.
  - Avoid reprinting huge commit diff. Filter specific content only.
- `web.run` called on GitHub repo and failed API/raw pages. Repo readable reference exists, but most useful evidence fetched via remote API. Don’t cite unavailable results or claim identified upstream fix.
- Actual source `inject_sb26.c` has no SystemStatus patch; layers only telephony logging.

## Reports / preservation still needed

`outputs/20261211-gpu-test/启动进展.md` currently updated **through attempt10 and prepared11**, NOT final11 findings.
Need append:
- attempt11 completed635246bytes,3samples successful,180sec no desktop.
- repeated exact SystemStatus main stack40/60.
- ring frames only169.051–169.886.
- evidence remote verified.
- recovery question-mark pending.
- note systemstatusd plist exists but process absent → next investigation, not conclusion.

`work/preserve_diagnostic_analysis.py` currently hardcodes attempt10 analysis files. Adapt/add11 to upload:
- corrected main-threads.txt
- recording-frames.json/contact
- updated report
- manifest11 if desired.
All raw attempt11 remote backed and SHA verified.

## Next steps

1. Inspect helper **systemstatusd plist + cached config**, actual executable presence and launchd failure logs. This is the immediate strongest unexplored clue.
2. Compare original stock service ownership (SpringBoard vs systemstatusd) and mkjobs transformations. Avoid duplicate services / blind enabling CommCenter.
3. Wait for pending manual Android recovery reply; verify AndroidB boot and root only if relevant. No root needed for temporary tests.
4. Prepare only evidence-backed minimal fix/diagnostic; if need test, package remotely, synchronize launchd cache, sign new Mach-O with `-Cadhoc`, validate signatures/APFS bytes/hash.
5. Preserve/update reports and analysis remotely.
6. DSU demand reading remains separate outstanding goal; never claim done. Existing strategy readonly mapping extents and small switchroot, no independent partitions.

## DSU / graphics reference retained

- system_gsi16GiB,1089extents; userdata_gsi2GiB,315extents.
- actual system APFS11077218304 bytes.
- metadata `work/phone-evidence/lp_metadata.bin` matches reread.
- loader `/home/tomid/kxnu/xnuloader/loader_06_usb_entry.inc`; `oem dsu` readonly, `load` preload; **never patch**.
- nativeUFS `/home/tomid/kxnu/xnu/files/bsd/dev/annibale/annibale_ufs_rw.inc`; registration currently GPT contiguous partitions.
- Future readonly DSU block mapper must validate extents/random reads, keep ephemeral data.
- Compression preferences false in3domains and var.skel, retain.
- GPU AIR lib SHA `3e6116e525f474643b7a9c360fce51e346dca11ea2d6bd43c3fc13aa4ec1371c`.
- phonezap SHA `e88906693d8f8663789d66e35bc67cbfc2df2571657b8cabec25dbc73e0d5160`.
- Full reboot before GPU reuse.

## 2026-12-11T03:25:00.219Z · assistant

目前仍会把 DSU 系统镜像完整加载到内存，`oem run` 只是启动入口，按需读取还没实现。我先确认这次重新进入后的连接状态，再查 SpringBoard 等待的 SystemStatus 服务配置。

## 2026-12-11T03:25:37.527Z · user

问题：第十一轮的三次线程栈和录帧已保存，手机已接受重启命令，但电脑又显示问号 FASTBOOT。请执行 `fastboot -s [DEVICE_SERIAL] reboot` 回安卓；若找不到设备，则松开音量键后长按电源。此次先停在安卓即可，我继续分析 SystemStatus 调用链。
回答：进安卓了

## 2026-12-11T03:26:08.100Z · assistant

已确认手机回到安卓 B 槽。发现一个值得核对的配置差异：当前提取目录的 SystemStatus 开关启用了独立守护进程，但测试包仍把服务注册在 SpringBoard，`systemstatusd` 的服务列表为空。我会核对手机实际使用的镜像，确认这是不是同一版本的配置。

## 2026-12-11T03:28:22.133Z · assistant

已确认系统镜像内的开关也启用了 `systemstatusd`，且守护进程文件存在。候选包已把三个服务按原版配置交给它，并同步更新 launchd 缓存、完成镜像读回校验。接下来临时启动验证，观察 SpringBoard 是否能越过这处等待。

## 2026-12-11T03:30:38.233Z · assistant

第十二轮已启动，正在等待 180 秒采样窗口结束。本轮会核对 `systemstatusd` 是否被拉起，以及 SpringBoard 是否离开原来的同步等待；暂时还不能判断修正是否有效。

## 2026-12-11T03:32:04.023Z · assistant

测试窗口尚未结束，电脑端暂时只显示问号 FASTBOOT，当前无法可靠读取日志。我会等到预设返回时间再检查一次，避免现在重启丢失诊断记录。

## 2026-12-11T03:33:52.117Z · assistant

这轮已越过此前的启动阻塞：`systemstatusd` 成功启动，日志首次出现 SpringBoard 完成启动、撤下苹果覆盖层的记录。不过后段还有进程重启，我正在核对录帧和退出原因，尚不能算稳定进入桌面。

## 2026-12-11T03:35:22.240Z · assistant

录帧后段是黑屏转圈，日志也给出了重启原因：内存不足，系统杀掉了 `backboardd`。SpringBoard 的 60 秒采样已进入正常事件循环，说明此前的 SystemStatus 等待已解除。下一步应优先解决整份系统镜像常驻内存造成的压力。

## 2026-12-11T03:37:07.115Z · assistant

第十二轮有了明确进展：

- 修正 SystemStatus 服务归属后，SpringBoard 已完成启动，撤下白苹果覆盖层。
- 随后因内存不足，`backboardd` 被系统杀掉，画面变成黑屏转圈，仍未稳定进入桌面。
- 目前仍完整加载约 **11.08 GB** 镜像到内存；下一步优先实现 DSU 按需读取。

日志已保存。手机重启后又出现问号 FASTBOOT，请先手动回安卓，停在那里即可。

[完整进展记录](outputs/20261211-gpu-test/启动进展.md)

## 2026-12-11T03:37:59.115Z · user

ok了，进安卓有root了

## 2026-12-11T03:38:05.729Z · assistant

我先确认安卓、B 槽和 root 状态，然后提取 DSU 映射做只读校验，继续实现按需读取。编译仍放在 [LAN_IP]，本地只保留小型工具和测试结果。

## 2026-12-11T03:39:17.552Z · assistant

已确认安卓 B 槽正常、root 可用。实现上先采用 loader 提供只读 DSU 虚拟块设备：XNU 缺哪一块，就从手机存储读取哪一块，复用现有读盘通道。等这条路径验证通过，再考虑原生 UFS 加速；先把约 11 GB 的常驻内存释放出来。

## 2026-12-11T03:42:47.823Z · assistant

现有用户态已经支持从小启动盘切换到只读 APFS 系统卷，可以复用。我要先验证 DSU 的碎片映射，重点检查跨 extent 边界的读取；这一步通过后，再用它替换当前的整镜像加载。

## 2026-12-11T03:46:41.853Z · assistant

只读校验已通过：1089 个 extent 的元数据 SHA-256 校验正常，读取的 37 个 APFS 元数据块校验无误，也取得了 20 组随机位置和跨边界样本。手机上的镜像与远端文件并非逐块相同，因此后续会以手机原始块样本为基准验证新 loader。

## 2026-12-11T03:53:24.736Z · assistant

## Goal and constraints

- Xiaomi 15 Pro **haotian / SM8750**, target serial **[DEVICE_SERIAL]**. Fix iOS white Apple and implement DSU demand reads to avoid loading **11,077,218,304 bytes (~11.08 GB)** into RAM.
- Repo `https://github.com/to-mid/haotian-ios26-port`, upstream K90 reference `https://github.com/iola1999/hackios-redmi-k90-annibale`.
- User explicitly authorizes root extraction, remote builds, temporary boot tests. Continue autonomously, **no subagents**.
- **Never flash, repartition, switch slots, enable/change/wipe DSU.** Preserve Android B.
- Other connected phone **3VZYD25325200214** is Huawei: never target.
- Local free space ~9 GB; keep system/cache images remote. Small tools, payloads, evidence locally only.
- Chinese concise progress updates ~60 seconds.
- Workspace `[USER_HOME]\Documents\Codex\2026-12-10\https-github-com-to-mid-haotian`.
- User-facing files only `outputs/`; scratch scripts and sources `work/`.
- Date 2026-12-11, Asia/Shanghai.
- Skills already applied/read: brainstorming, writing-plans, Code. User already authorized execution; do not ask redundant approvals or spawn agents.

## Current phone state

Latest user: **“ok了，进安卓有root了”**.
Verified this turn:

```
ro.product.device=haotian
ro.boot.slot_suffix=_b
sys.boot_completed=1
uid=0(root) ... context=u:r:ksu:s0
```

**Phone remains Android B with root. No reboot/test started this turn. No pending question.**

## Tools/access

- Python `[USER_HOME]\AppData\Local\Programs\Python\Python310\python.exe`
- ADB/fastboot `C:\platform-tools\adb.exe`, `fastboot.exe`
- SSH Paramiko `[LAN_IP]`, user **tomid**, password **[REDACTED_CREDENTIAL]**.
- `work/remote_diag.py 'REMOTE COMMAND'` executes remote command, 45-second timeout.
- `$env:PYTHONIOENCODING='utf-8'`, Python remove `SSLKEYLOGFILE`.
- Tools through `functions.exec` → `tools.exec_command`, `tools.apply_patch`, `tools.write_stdin`, `tools.view_image`.
- PowerShell pipes occasionally fail with dotnet named-pipe access denied. Avoid pipelines when possible.
- After loader reboot, host usually shows **`???????????? fastboot`**. Both serial addressing attempts fail; user manually recovers. Bounded scripts only, no repeated hanging commands.

## Last completed test: attempt12 major progress

Previously attempt11 showed SpringBoard main stalled repeatedly in SystemStatus sync XPC, via telephony provider/status bar startup.

Found mismatch:
- Actual phone APFS and extracted rootfs have:
  `System/Library/FeatureFlags/Domain/SystemStatus.plist`
  = `{'EmbeddedDaemon': {'DevelopmentPhase': 'FeatureComplete'}}`.
- Old helper registered these 3 MachServices in SpringBoard, while `systemstatusd` job had empty services:
  - `com.apple.systemstatus`
  - `com.apple.systemstatus.publisher`
  - `com.apple.systemstatus.activityattribution`
- Stock conditional job rules require **systemstatusd** ownership when flag enabled.
- Moved only those services between two jobs, updated launchd cache, verified unique ownership/APFS readback. Kernel/all binaries unchanged.

Attempt12:
- Payload `work/xpc-test/run-payload-systemstatus.bin`
- SHA **`9edfe14e82854c2b02b3df367a099fcc6b5f79443f376f80f022ddbab89a8c5b`**
- Remote helper `/home/tomid/haotian-tests/20261211-linear/systemstatus/helper`
- Kernel SHA **`290974c709d1f5cca900b278b9c531bc193a6f612d70839f4888180d356faaf6`**, 21,452,728 bytes.
- Helper 6,406,144 bytes, SHA `536ee1496d85133c09ea0d23aa0fa2997c6ee5bb55d625c57d439cac3d0e728d`.
- Full log **1,441,978 bytes**.
- systemstatusd PID54 launched.
- SpringBoard **finished startup**, backboardd explicitly logged:
  `explicitlyDismissed:YES finishedStartup:YES`
  `Dismissing overlay: didFinishFirstBoot`
  `... shell launched (SpringBoard.28...)`.
- At 60-second diagnostic sample, SpringBoard main is in normal UIApplication/CFRunLoop, no SystemStatus stall.
- **Not stable desktop yet**: at kernel time **201.578 sec**, memorystatus killed backboardd PID32 for **vm-pageshortage**. Then backboardd/SpringBoard restarted.
- Ring recording retained last10 frames **237.225–237.592 sec**, **black spinner** after restart. Cannot claim earlier desktop rendered.
- Memory wired **10935–11233 MB**, available **431→185 MB**, real page shortage. Full image preload dominates memory.
- All raw and analysis evidence saved locally/remotely with SHA readback:
  `outputs/20261211-gpu-test/attempt-12-systemstatus/`
  remote `/home/tomid/haotian-tests/20261211-linear/attempt-12-systemstatus/`.
- Report `outputs/20261211-gpu-test/启动进展.md` through attempt12. Last paragraph still says Android recovery pending; now verified recovered, update later.

Existing reusable scripts:
- `work/xpc_test_device.py PHASE PROFILE`, profiles through **systemstatus** attempt12. Phases boot/bootloader/load/run/collect.
- Currently `load` always full `oem dsu load` → **do not use this phase for new demand mode**.
- `collect_diagnostic_long_extras.py`, `preserve_diagnostic_long_result.py`, `inspect_diagnostic_long.py`, `symbolicate_long_bootdiag.py` now accept argument `attempt-12-systemstatus` or default11. Add future attempt names when needed.
- `recover_android.py 12`: now immediately stops if question-mark FASTBOOT serial appears, instead of wasting retries.
- `preserve_diagnostic_analysis.py` uploads11/12 analysis+report/recovery.

## Current work: DSU demand mode design

Chosen initial architecture: **loader read-only virtual Block I/O** over DSU extents, using **existing kernel UFS mailbox**. Avoid kernel changes/native UFS initially.

- Add virtual partition **`dsu_system`** to loader’s `block_shared` table, backed by DSU `system_gsi` fragments in raw userdata.
- Kernel sees `/dev/ufs_dsu_system`, existing UFS driver handles reads via mailbox. Virtual entry **unit=0xffff, lun=0xff**, must never map contiguously via native driver.
- Require **`ufs=2 ufs_native=0 bootcpu=1`**, loader remains on core0 serving reads.
- Small bootstrap APFS via payload **`rdimage`** becomes md0, current verified helper via `ramdisk` becomes md1.
- Existing static helper init supports **`root_apfs=ufs_dsu_system`** to mount readonly and switch root.
- No `oem dsu load`. Only small bootstrap/helper stay RAM.
- Preserve successful SystemStatus fix, GPU configuration, compression disabled.
- First gate: temporarily boot loader only, bind metadata and compare small direct demand-read samples with Android raw-block baselines. **Do not mount kernel root before this passes.**

Plan saved:
`work/docs/plans/2026-12-11-dsu-demand.md`

### Critical discovery: NO firmware FV rebuild necessary

Known working temporary boot image:
`work/xpc-test/Mu-haotian-dsu.img`
remote `/home/tomid/Mu-haotian-dsu.img`
- 2,367,488 bytes
- SHA **`a179e659bd9f149a056d2bd6a168f6b896aa9717c412aa9cfd0cc292599b710f`**
- Android boot **header v1**, page likely4096.
- Kernel segment = gzip(**BootShim + 3MiB FD + XNUP(loader.efi)**) + DTB.
- decompressed length **3,307,952**, **XNUP offset3,146,096** (= 3MiB +368 shim).
- DTB unused gzip tail **949,118 bytes**.
- XNUP contains `loader.efi`, old EFI161792bytes.
- Firmware `XnuLoader.c` explicitly loads loader.efi entry from payload; can replace ONLY that entry, preserve BootShim/FD and DTB byte-for-byte.
- Do not waste time building udada/FV. FV space issue irrelevant here.

## DSU metadata and this turn’s validation

Existing metadata:
`work/phone-evidence/lp_metadata.bin`, **38136 bytes**
Layout `work/phone-evidence/dsu-layout.json`.
- system_gsi **16GiB logical**, **1089 extents**, attributes1, first_extent315.
- userdata_gsi2GiB315extents.
- Only backing device `userdata`, size **514,093,723,648**.
- system image APFS actual container bytes **11,077,218,304**.
- Loader old report finds metadata raw partition offset **0x1837000**, first system sector **0x1013000**.
- Snapshot re-read is byte-identical to old metadata.
- Host validates SHA256 geometry, header, tables; device/source/range/alignment/nonoverlap checked.
- **Full metadata header+tables FNV64 pin = `aefd51cae6dc43a4`**.
  - Hash bytes `raw[4096:]` exact header_size+tables_size, not geometry.
  - Host SHA checks establish source; FNV pin detects stale/different metadata in loader, not an adversarial security mechanism.
- Captured20 raw samples incl random offsets and 4 real extent crossings within system length.
- APFS37 metadata checksums checked, **0 bad**; SystemStatus flag independently verified.
- Total successful validation reads **1,277,952 bytes**.

New script successfully run:
`work/snapshot_dsu_readonly.py`.
Artifacts:
- `work/dsu-demand/lp_metadata.bin`
- `work/dsu-demand/snapshot.json` (metadata, full1089extents, sample offsets/length/SHA256/FNV)
- `work/dsu-demand/sample-000.bin` …019.bin
- user report `outputs/20261211-gpu-test/dsu-readonly-validation.json`.

**Important source mismatch:** Android file path `/data/gsi/dsu/dsu/system_gsi.img.0000` reads random-looking bytes, raw userdata extents read valid NXSB. Also remote `/home/tomid/userland/userland/system26.apfs` does NOT match phone block0. Do NOT assume either is byte-identical reference. Likely encrypted file view/raw patched system and remote rebuild differences; exact cause not established.
- Initial validations trying to compare those failed safely at offset0.
- Correct baseline is current phone raw-block samples; compare new loader against those.
- User already told source files differ and raw phone is authoritative.
- Existing `work/inspect_phone_dsu.py` supplies `PhoneImage` to APFS reader, hard read budget24MiB/500calls, good for selective metadata.

## New implementation files — WRITTEN BUT NOT RUN/COMPILED YET

All local under `work/dsu-demand/`:

1. **`extent_read.h`**
   - Pure C standalone readonly mapper `dsu_map_read`.
   - `struct dsu_read_extent {uint64_t first, bytes, userdata_offset;}`
   - Binary search logical range; splits cross-extents; bounds/overflow checks; callback read; backing error propagation; no allocation.
2. **`test_extent_read.c`**
   - Host tests: whole concatenated image, unaligned cross-fragment reads, EOF0, pastEOF, integeroverflow, physicalbounds, hole, zero map count, backend failure.
   - Uses independent expected physical concatenation, no implementation-mirroring test.
3. **`loader_dsu_demand.inc`**, ~190lines
   - Included after existing dsu_find in loader06.
   - Frozen map from validated parsed extents.
   - `dsu_read_blocks`: 4096aligned, maxBLOCK_BUFFER_SIZE4MiB, checked range, calls mapper/backing UEFI reads.
   - fake `write_blocks` always EFI_WRITE_PROTECTED, never backing write.
   - `dsu_demand_register`: synthetic table entry `dsu_system`, unitffff/lunff, clears native offering, disables both mailbox writable partition indexes (`block_darwin_var_part` and `block_darwin_nvram_part`=-1).
   - `dsu_demand_command`: takes pinned16hex fingerprint, only while idle/not resources held, finds matching metadata, validates4K extents, initializes readonly fake EFI, drops `resident_rd_size=0`, registers.
   - `dsu_demand_stage_read`: command aligned offset/length, stages small read into block_buffer for fastboot get_staged.
   - **Audit error paths/rebind semantics**: alignment failure after setting new fingerprint doesn’t restore prior fingerprint; partial map modification possible if rebinding malformed map. Known pinned map allaligned so initial bind fine, but improve atomic rebind if appropriate.
4. **`work/build_dsu_demand.py`**, big Python script:
   - **Not executed yet. Immediate next step audit then run.**
   - Paramiko uploads above3files + metadata/snapshot into new remote `/home/tomid/haotian-tests/20261211-dsu-demand`.
   - Remote build code embedded string:
     - asserts `xnuloader` destination absent, copies existing working sources there, excludes efi/obj/prebackups; copies common directory.
     - Exact unique anchored patches, assertions fail safely if source differs.
     - Patches loader01 global `dsu_demand_on`, disables persistent `find_log_partition` when demand enabled.
     - Patches loader03 forward register prototype and call before shared magic.
     - Patches loader05 enforce ufs2/nativeoff/otherbootCPU for mode.
     - Patches loader06:
       - FNV hash helper/global `dsu_required_fingerprint`;
       - filter metadata parse by full header+tables fingerprint;
       - require one backing block device nameduserdata, descriptor bounds;
       - check targetsource0, nonzerocount, sector/count overflow and totaloverflow;
       - include new inc before `dsu_patch_data`;
       - new dispatch **`oem dsu demand HASH`** and **`oem dsu read OFF LEN`** before generic dsu command.
       - offsets **15** after `"oem dsu demand "`, **13** after `"oem dsu read "`.
     - Compile host mapper tests ASan+UBSan.
     - Extract actual enhanced dsu_parse into a host C harness, run correctmetadata/pinmutation/truncation/targetsource/zerocount/overflow tests. Disable alignment sanitizer because liblp packed unaligned uint64 fields are valid AArch64.
     - Build isolated loader using existing build.sh with `EXTRA_CFLAGS=-DDIRECT_PHONE_PLAT -DPHONE_PLAT_HAOTIAN`, `LOADER_VERSION=dsu-demand-01`. BUILD_ID unset→honestunknown; source hashes manifest.
     - Repack old temporary boot image replacing only appended XNUP loader.
     - Saves/downloads only ~2.4MiB new bootimg and manifest.
   - **Potential bug to check:** repacker recomputes Android SHA1 id at576 and adds **three zero uint32s** after kernel length, assuming v1 zero recovery_dtbo included. Check actual `/home/tomid/kxnu/prebuilt/uefi/mkbootimg.py` semantics before boot. Can use mkbootimg or preserve original header fields/update id correctly.
   - Repacker assumes rsize=secondsize=0 and header1; asserts source exactSHA. Preserves prefix/DTB roundtrip.
   - Exact anchor for `oem dsu` dispatch not verified yet; assert will catch.
   - If build fails after destination created, **do not blindly rerun** because assert destination absent. Inspect, fix isolated source/resume or archive failed testfolder and rebuild safely. Original `/home/tomid/kxnu/xnuloader` remains unchanged.

## Remote sources and useful facts

- Working kernel+loader git root `/home/tomid/kxnu`, xnu is same repo subtree.
- Existing uncommitted original changes:
  - `xnuloader/loader_06_usb_entry.inc`
  - `xnuloader/platform_private.h`
  - untracked `common/devices/haotian.conf`, `.platform.c`.
  Preserve them.
- New source copied in isolated build to avoid modifying original.
- Loader relevant:
  - `loader_03_ufs_block_watch.inc`: block table, block_start(), block_poll(), BLOCK_MAX_PARTS160, BLOCK_BUFFER_SIZE4MiB.
  - `loader_06_usb_entry.inc`: old DSU parse/find/load/patch; **never invoke patch**.
  - `loader_05_layout_run_kernel.inc`: run setup, bootcpu, ufs args.
  - `loader_04_fault_payload_nvram.inc`: payload entries `ramdisk`, **`rdimage`**; rdimage becomes resident smallboot/md0, payloadramdiskmd1.
  - `loader_01_base_log_dt.inc`: staged_data/staged_len/block_buffer; log fallback boot_a default0; newmode disable log persistence altogether.
  - loader03 service runs core0 watch loop when kernel secondary. If kernel samecore, diskread mailbox cannot work; forcebootcpu1.
  - `hc_list_is_uefis()` returns true if hcunknown, otherwise verifies controller list.
  - platformhaotian `skip_ufs_arbitration=1` currently, native disabled firsttest.
- Kernel driver:
  `/home/tomid/kxnu/xnu/files/bsd/dev/annibale/annibale_ufs.c`
  and `annibale_ufs_rw.inc`.
  Existing table receives synthetic entry transparently; ufsnative disabled. Exports `/dev/ufs_NAME`, rufs_NAME.
- Userland:
  `/home/tomid/userland/userland/src/boot/stage0.c` static:
  mounts md1 `/annibale`, binds jobs/cache ifsystempaths exist, exec `/annibale/sbin/init`.
  Current helper init supports `root_apfs=DEV`.
  `init_mount.inc:598 flash_root()` mounts `/dev/DEV` readonly at `/flash`, bindshelperjobs/cache/Metal, switchroot sysctl, bootvolume→`/private/preboot`, md1rebound.
  Synthetic system contains `/sbin/launchd.ios`; init checks it exists, only falls back to `/sbin/launchd` for originalstock ifabsent. No infinite stage0 loop.
  Cryptex mounting fallback accepts existing directories `/System/Cryptexes/OS` andApp in synthetic system.
  **Bootstrap directories** at least `sbin`, `annibale`, `dev`, `flash`, `Cryptexes/OS`, `Cryptexes/App`; may needSystem/LibraryLaunchDaemons pathstage0 lstat simplyskips absent.
  Existing static stage0 `/home/tomid/userland/userland/obj/stage0`,52KiB.
  Existing helper static init86KiB (sameverifiedhelper).
  `build.sh` FLASHBOOT_ONLY path demonstrates minimal boot APFS build. Do not runfullbuild or mkbbfw unnecessarily.
  Static programs libmini no dyld needed; SDKlink arguments knownfromprevious tools.
- APFS builder `/home/tomid/userland/tools/apfs/mkapfs.py -z --plain fw -o ... Boot=...`.
- Signing: **ldid -S -Cadhoc** mandatory flags2, else nonplatform binary panic. Alreadysignedstage0 should verifyflags beforeuse; re-sign copiedfile not original ifneeded.
- Crosscompiler `/usr/bin/clang-21`, SDK `/home/tomid/build/hackios-raphael/out/theos-sdks/iPhoneOS16.5.sdk`, linker `/home/tomid/haotian-tests/20261210-air-arm64e/toolchain/linux/iphone/bin/ld`.
- ldid `/home/tomid/haotian-tests/20261210-air-arm64e/ldid`.
- For local symbolication remote splitcache `/home/tomid/userland/ios26/23G90__iPhone18,3`, full symbols1GiB local names available via mmap. No downloads.

## Immediate next steps

1. Audit **new build script and new inc**, fix clear issues, then run `work/build_dsu_demand.py` remotely. No build/test has run yet.
2. Resolve exact-anchor/compiler/test errors in isolated folder only. Verify Android boot image id and repack preservation.
3. Prepare a bounded serial-targeted **loader-only validation script**:
   - verifytargetAndroidB/root ifneeded;
   - adb rebootbootloader → temporary fastboot boot newimg;
   - validate productxnuloader/versiondsu-demand-01;
   - `oem dsu demand aefd51cae6dc43a4`;
   - for each snapshot sample: `oem dsu read <hexoffset> <hexlen>`, get_stagedsmallfile, compareSHA256exact;
   - negativebounds/unaligned tests fail; avoidwrites.
   - Stop before kernel if any mismatch.
4. Build smallbootstrap and new XNUPkernel/helper/rdimage remotely; preserve graphics/SystemStatusfix.
   - root_apfs=ufs_dsu_system ufs=2 ufs_native=0 bootcpu=1
   - existingkernelmemsize2ce000000 enoughnowwithout11GBpreload.
   - loader_return_after bounded180 orlongerifmailboxslowsboot.
   - **No `oem dsu load`**.
5. Temporary kerneltest, logs/frames/memory/rootmount evidence; preserve all withhashreadback; recoverAndroidB (manualifquestionmark).
6. Update reportAndroidrecoverednow, validationresults andrealfunctionalstatus. Don’tclaimDSUdemandcompletebeforeonphoneverification/stabledesktop.

Last user-facing update:
> 只读校验已通过：1089 个 extent 的元数据 SHA-256 校验正常，读取的 37 个 APFS 元数据块校验无误，也取得了 20 组随机位置和跨边界样本。手机上的镜像与远端文件并非逐块相同，因此后续会以手机原始块样本为基准验证新 loader。

## 2026-12-11T03:53:29.086Z · assistant

我继续做 DSU 按需读取验证。先检查并编译新的只读 loader，再用手机上的原始块样本比对；通过后再启动内核，观察内存占用和桌面启动情况。

## 2026-12-11T03:54:37.998Z · assistant

已确认手机在安卓 B 槽，ADB root 正常。上一轮已解决 SystemStatus 阻塞，SpringBoard 能完成启动；随后 backboardd 被内存不足杀掉。接下来先验证能否省去约 11 GB 的整镜像预加载。

## 2026-12-11T03:57:17.870Z · assistant

新 loader 已编译通过，跨 extent 读取、越界和溢出检查的主机测试也通过了。手机已接受临时启动命令，目前在等 loader 的 USB 重新枚举，尚未启动 iOS 内核。

## 2026-12-11T03:57:52.155Z · assistant

手机上的按需读取校验已通过：20 组随机位置及跨 extent 样本全部与安卓原始块一致，7 组非法读取均被拒绝。接下来用小引导镜像启动内核，直接从 DSU 读取系统，不再执行整镜像加载。

## 2026-12-11T04:00:09.067Z · assistant

第一轮内核已启动，但小引导镜像中的 `/sbin/launchd` 没有执行权限，返回了 errno 13。这是我打包时漏掉的权限设置；我会修正并读回检查。本轮还没走到 DSU 系统挂载。

## 2026-12-11T04:01:04.852Z · user

需要重启到安卓吗？

## 2026-12-11T04:01:16.798Z · assistant

需要重新启动一轮，但你先不用手动操作。我先保存日志，再尝试自动重启；修正版已打包好。若 USB 又出现问号序列号，我再请你协助。

## 2026-12-11T04:02:33.236Z · assistant

需要回安卓一次。自动重启后又出现问号 FASTBOOT，电脑无法控制。

请执行 `fastboot -s [DEVICE_SERIAL] reboot`；失败则松开音量键，长按电源回安卓。无需重新 root。

DSU 按需读取的 20 组样本已全部验证一致，小引导镜像的权限也已修好，恢复后继续测试挂载。

## 2026-12-11T04:12:54.797Z · user

进fastboot了

## 2026-12-11T04:12:59.758Z · assistant

我先确认 FASTBOOT 设备，再临时启动修正版，继续验证 DSU 系统挂载和内存占用。

## 2026-12-11T04:14:46.474Z · assistant

DSU 按需挂载已成功：内核直接读到了手机上的 System APFS 卷，没有预加载 11 GB 镜像。

现在停在切换根目录前：helper 缺少空目录，音频和 Metal 驱动的挂载目录也未准备好。我继续修正这段初始化逻辑。

## 2026-12-11T04:16:08.482Z · assistant

这次系统卷只读挂载正常，停止点是 helper 的初始化检查。它还默认要求持久化 `/var`；这条测试路径需要显式改用 RAM `/var`。我会保留 SystemStatus 修复，并让下一版兼容现有系统目录。

## 2026-12-11T04:20:53.921Z · assistant

修正版已编译并校验完成：补齐空目录、处理现有驱动链接和已安装应用，并增加 RAM `/var` 选项。SystemStatus 配置及其余 138 个 helper 文件保持一致。

本轮日志已保存。我现在重启，准备下一轮切根测试。

## 2026-12-11T04:21:36.848Z · user

问题：手机重启后再次显示问号 FASTBOOT，电脑无法寻址。请重新进入一次可识别的 FASTBOOT；可以先长按电源回安卓，再执行 `adb -s [DEVICE_SERIAL] reboot bootloader`。看到 `fastboot devices` 显示 `[DEVICE_SERIAL] fastboot` 后告知，无需 root。
回答：已重新进入 FASTBOOT

## 2026-12-11T04:21:43.819Z · assistant

继续启动下一轮。这次主要检查能否完成 DSU 切根、进入 launchd，以及内存占用是否明显下降。

## 2026-12-11T04:23:22.447Z · assistant

## Goal / constraints

- Xiaomi 15 Pro **haotian / SM8750**, serial **[DEVICE_SERIAL]**. Fix iOS white Apple and use DSU demand reads instead of preloading **11,077,218,304 bytes (~11.08 GB)** into RAM.
- Repo `https://github.com/to-mid/haotian-ios26-port`; reference `https://github.com/iola1999/hackios-redmi-k90-annibale`.
- User authorizes root extraction, remote compilation, temporary boot tests. **Continue autonomously; no subagents.**
- **Never flash, repartition, switch slots, modify/enable/wipe DSU.** Preserve Android **B**.
- Huawei **3VZYD25325200214** also connected; never target it.
- Local space ~9 GB: keep full images remote; small payloads/evidence local.
- Chinese concise progress updates, ≤60 seconds apart.
- Workspace `[USER_HOME]\Documents\Codex\2026-12-10\https-github-com-to-mid-haotian`.
- Scratch/source in `work/`; user deliverables only `outputs/`.
- Skills brainstorming, writing-plans, Code already read/applied earlier.
- Remote SSH: **[LAN_IP]**, **tomid**, password **[REDACTED_CREDENTIAL]**.
- Python `[USER_HOME]\AppData\Local\Programs\Python\Python310\python.exe`.
- ADB/fastboot `C:\platform-tools\adb.exe`, `fastboot.exe`.
- Set `PYTHONIOENCODING=utf-8`; Paramiko scripts remove `SSLKEYLOGFILE`.
- `work/remote_diag.py 'REMOTE COMMAND'`, timeout45 sec.
- Tools `functions.exec` → `tools.exec_command`, `tools.apply_patch`, `tools.write_stdin`, `tools.view_image`.

## LIVE state — immediate next step

**Attempt15 loader boot is currently running in command session `66418`. Poll it first.**
Invoked:
```
python work/run_dsu_kernel.py boot
```
Output already confirmed:
```
product: haotian
current-slot: b
Sending boot.img ... OKAY
Booting ... OKAY
```
Script waits for `xnuloader`, binds DSU fingerprint, verifies block0. **Kernel attempt15 has NOT been started yet.**

User just manually recovered and said **已重新进入 FASTBOOT**. No pending user question. Latest commentary:
> 继续启动下一轮。这次主要检查能否完成 DSU 切根、进入 launchd，以及内存占用是否明显下降。

Once boot completes successfully:
```
python work/run_dsu_kernel.py run
```
Default now **attempt-15-dsu-demand**, with latest helper03 payload.

## Established progress

### Attempt12: resolved original SystemStatus startup block

- Phone system feature flag `SystemStatus/EmbeddedDaemon = FeatureComplete`.
- Moved three MachServices from SpringBoard to systemstatusd in helper and regenerated launchd cache:
  `com.apple.systemstatus`, `.publisher`, `.activityattribution`.
- systemstatusd launched. backboardd logged SpringBoard **finishedStartup:YES**, **Dismissing overlay: didFinishFirstBoot**, shell launched.
- At60-sec sample SpringBoard main in normal UIApplication/CFRunLoop.
- **No stable desktop proven**: at kernel201.578 sec memorystatus killed backboardd for **vm-pageshortage**, then UI restarted. Last10 frames at237sec black spinner.
- wired **10935–11233 MB**, available431→185MB. Full preload dominates RAM.
- Verified helper `/home/tomid/haotian-tests/20261211-linear/systemstatus/helper`.
- Kernel SHA **290974c709d1f5cca900b278b9c531bc193a6f612d70839f4888180d356faaf6**, 21,452,728B; reused unchanged.
- Attempt12 payload SHA **9edfe14e82854c2b02b3df367a099fcc6b5f79443f376f80f022ddbab89a8c5b**.
- Helper image6,406,144B SHA **536ee1496d85133c09ea0d23aa0fa2997c6ee5bb55d625c57d439cac3d0e728d**.

### DSU loader demand mode now works on phone

Architecture:
- Read-only synthetic loader Block I/O partition **dsu_system**, backed by DSU extents inside userdata.
- Existing XNU UFS mailbox exposes **/dev/ufs_dsu_system**.
- Native UFS disabled; kernel on different core:
  **root_apfs=ufs_dsu_system ufs=2 ufs_native=0 bootcpu=1**.
- Small bootstrap4MiB via payload **rdimage**→md0; helper~6.1MiB via **ramdisk**→md1.
- **Never execute `oem dsu load`** for these tests.
- Loader virtual partition unitffff/lunff; writable mailbox partition indexes disabled, native offer cleared; log persistence disabled in demand mode.
- Frozen map prevents metadata mutations during reads.

Metadata:
- 1089 extents, logical16GiB, userdata514,093,723,648B.
- Full metadata header+tables FNV64 pin **aefd51cae6dc43a4**.
- Metadata SHA **0fd008710a4c6e47009e01acf36b53d105df34f6c3c68e23907535b37197a31d**.
- Raw metadata partition offset0x1837000; first system sector0x1013000.
- SHA256 geometry/header/tables validated on host;37 APFS metadata blocks checksum0 failures.
- 20 raw phone samples (incl4 real extent crossings), all loader reads **exact SHA256 matches**;7 invalid read tests rejected.
- Android `/data/gsi/...system_gsi.img.0000` and remote `system26.apfs` are **not byte-identical** to phone raw DSU. Phone raw blocks authoritative. Remote reference useful for layout only, do not claim identity.

Artifacts:
- `work/dsu-demand/extent_read.h`, `test_extent_read.c`, `loader_dsu_demand.inc`.
- Isolated remote source/build:
  `/home/tomid/haotian-tests/20261211-dsu-demand/xnuloader`.
- Original `/home/tomid/kxnu/xnuloader` unchanged.
- Host mapper ASan/UBSan tests and actual enhanced metadata parser tests pass.
- Loader **dsu-demand-01**, EFI164864B SHA **b9a580f3f98246cdfe481352c0b99b570762b2c3fcccd03d30ce42628f9e19ab**.
- Temporary image `work/dsu-demand/Mu-haotian-dsu-demand.img`,2,369,536B SHA **ba16e1df1a7d5c81f13419ba2fc320a4b06a4b91cb901258d7c9ea5a30d279e5**.
- Repacked only XNUP appended loader entry; BootShim+FD and DTB preserved. Android bootv1 pagesize2048, **ramdisk5B** preserved. Legacy SHA1id validated/recomputed correctly.
- Known original image SHA **a179e659bd9f149a056d2bd6a168f6b896aa9717c412aa9cfd0cc292599b710f**.
- Scripts:
  `work/build_dsu_demand.py` (completed isolated build; don't rerun overwrite).
  `work/validate_dsu_loader.py` (20-sample gate completed).
- Validation records outputs:
  `dsu-readonly-validation.json`, `dsu-loader-validation.json`, `dsu-demand-build.json`, `dsu-loader-readonly/`, `dsu-evidence-hashes.json`.

### Attempt13: bootstrap mode error, fixed

- First demand kernel test launched, no full preload.
- Bootstrap `/sbin/launchd` copied source0644 → PID1 exec errno13/panic.
- Corrected to0755; APFS inode readback and content verified. Adhoc flags2 verified.
- Full log96,518B/evidence preserved local+remote `attempt-13-dsu-demand`.
- Not a DSU mapping failure; no system root mount reached.

### Attempt14: REAL PHONE DSU SYSTEM MOUNT SUCCEEDED

- Fixed bootstrap, kernel unchanged.
- Logs:
```
=== init: process 1, started as /annibale/sbin/init ===
-- the iOS root volume on /dev/ufs_dsu_system as the root --
apfs: device 2,141: requests to it are worth putting together
apfs: volume 0 "System"...243891 files,245759 directories,2696621 blocks...
[ ok ] mount the iOS volume read only
```
- **Demand kernel mount proven**, no11GB RAM image.
- Stopped before switchroot due helper assumptions:
  1. `/annibale/empty` missing → NanoLaunchDaemons/LaunchAngels bind failures.
  2. Metal/Audio destinations are preexisting symlinks → `mount_dir` rejects non-directory.
  3.50 staged app directories still exist, but files already moved into `/Applications`; old code attempts synthetic names, getsEEXIST and considers failure.
  4. Anticipated next block: helper default `root_apfs` requires persistent darwin_var. Must explicitly use transient RAM var for read-only DSU test; don't format anything.
- No panic here; init cleanly halts after root setup failure.
- Log97,995B plus screenshot/empty recording saved and SHA-readback verified:
  local `work/xpc-test/attempt-14-dsu-demand`,
  outputs `outputs/20261211-gpu-test/attempt-14-dsu-demand`,
  remote `/home/tomid/haotian-tests/20261211-linear/attempt-14-dsu-demand`.

## Latest helper03 — compiled and validated, next test candidate

Local modified source:
`work/dsu-demand/init-source/init_mount.inc` (init.c unmodified download).
Remote:
`/home/tomid/haotian-tests/20261211-dsu-demand/helper-03/`

Changes:
- Added `helper/empty/`.
- `prepare_bundle(relative,to)`:
  if destination symlink, require exact expected `/annibale/lib/...` target plus resolving to directory; accepts verified existing link.
  Else synthetic mount directory+bind as before.
- Existing installed applications:
  require installed directory and nonempty regular Info.plist≤1MiB.
  If staged Info.plist exists, compare bytes.
  If staged Info absentENOENT, accept installed manifest and log staged files already moved.
  This is normal converted system layout:50 staged skeletons remain, all real app Info.plist live underApplications.
  New synthetic name created only if destination absent.
- `var_is_apfs`: explicit boot arg **dsu_ramvar=1** returns0 before opening persistent data; mounts RAM `/private/var`, seeds helper var skeleton as usual.
- SystemStatus jobs/cache unchanged; other138 helper files verified byte-identical.
- No real storage write added.
- New static init built with clang21 + known cctools linker, not broken xnu-clang wrapper ld64 path.
- CodeDirectory flags2 and all17 pages verified for SHA1/SHA256; chmod0755 verified in APFS.
- Remote reference APFS checked50 apps layout (NOT phone identity).
- New helper image6,410,240B SHA **4c7ded6b0bf56892754dd7271a224d58305866b75316b0f760a12180334941db**.
- **Latest payload** `work/dsu-demand/run-payload-dsu-demand.bin`,32,057,784B SHA:
  **5b9a1d70b428fb1a6befb2d7793ab7558d643682355b4369d241ce254f02aa40**
- Manifest `work/dsu-demand/payload-manifest.json`;
  user `outputs/20261211-gpu-test/dsu-demand-helper03.json`.
- Kernel unchanged SHA290974...
- Bootstrap unchanged from corrected payload02,4MiB SHA
  **4bf011b5fea3ab60775960379f8d9d026321640fc00fa2d8d852166c91bc981e**.
- cmdline:
```
-v launchd_unsecure_cache=1 metal=1 adreno8=23 adreno8_keep=1
adreno8_return=0 adreno8_speed=3 adreno8_secure_preflight=4
adreno8_pause=0 adreno8_fine=0 adreno8_watch=0
rec_mb=16 rec_scanout=0 rec_ring=1
loader_return_after=240 rec_secs=210
root_apfs=ufs_dsu_system ufs=2 ufs_native=0 bootcpu=1
epoch=1796962828 dsu_ramvar=1
```
- memsize **2ce000000** preserved.
- Build script `work/build_dsu_root_helper.py`, completed; refuses overwrite completed manifest. Build warning about missing default `/System/Library/Frameworks/` harmless static link.
- `work/prepare_dsu_demand_payload.py` creates corrected payload02; don't rerun existing directory.

## Device scripts / next operations

`work/run_dsu_kernel.py`:
- Default **attempt-15-dsu-demand**; explicit secondarg supports13/14/15.
- `boot`: validates haotian/B and boot image hash, temporary fastboot boot, waits45sec forxnuloader, checksversion, binds pin, comparesblock0.
- **Session66418 is doing this now.**
- `run`: validates prior20sample gate, version/product and latestpayloadhash; stage32MB then `oem run`. No fullimage load.
- `collect`: getvarresult, loaderlog; finds `kernel returned: log at ADDRESS, N bytes`, stages raw log≤4MiB, downloads recording and screenshot.
- Kernel can return quickly on setup failure. After ~10–20sec query `getvar result`; if returned collect immediately. If running, monitor boundedly while continuing useful work, ≤60sec updates.
- Timing weird: kernel log timestamps may start~80/150sec although wall runtime onlyseconds (firmware counter origin). Don't confuse logs timestamp with elapsedwall.
- 240sec run limit if reachesUI.
- `work/preserve_diagnostic_long_result.py attempt-15-dsu-demand`:
  copies evidence outputs, convertsBGRA1440x3200screen toPNG, uploadsallraw to remote linear/attempt15 with SHA256readback.
- `work/inspect_diagnostic_long.py attempt-15-dsu-demand` parsesRWREC003 and framecontact; **if recording n=0 script likely errors** (zero-sizeimage); inspect headerfirst. Earlier attempts13/14 recordingempty so skipvisualinspection.
- `work/recover_android.py 15`: after evidence, rebootloader, boundedADBcheck, immediately stops if FASTBOOT serial all`?`. Supports04–15.
- Fastboot after loader reboot **consistently appears`???????????? fastboot`** to this tool host. Cannot address. Manualuser recovery needed. Do not loop long or useuntargeted reboot.
- Lastmanualquestionanswered already. If next recovery fails, ask user only after candidate/logs ready; they can longpower→Android then `adb -s [DEVICE_SERIAL] reboot bootloader`, or reenterfreshFASTBOOT. Root not needed for currenttests.

## Further expected issues / useful source facts

- Source `/home/tomid/userland/userland/src/boot/init.c` includes init_mount.inc, init_weights.inc.
- `flash_root`: mountsystemRO `/flash`; bindhelperjobs/xpc; verifyapps; switchroot sysctl `kern.annibale_switch_root` with `/flash private/preboot`; `mount_cryptex` fallback accepts real `/System/Cryptexes/OS`+App dirs; rebindmd1from `/private/preboot/annibale` to `/annibale`; flash_root_mode1.
- Real converted system has `/sbin/launchd.ios`; init choosesit (doesn't loopstage0). Stockoriginalfallbackonlyifmissing.
- CMCapture bind runs after flashroot, then `mount_writable()` RAMvar nowexplicitarg. Watch for nextfailures there.
- Existing SystemStatuscache mustremain helperowned.
- Originalworkingroot/sysramfullimage unmodified. NewhelperdoesnotwriteDSU.
- NativeUFS disabled. Loadercore0 servicesmailbox while kernelphysicalcore0x100; kernelcpus=1 bootcpu1. This already works forAPFSmount.
- Direct source /remote reference image symlinks:
  Audio driver→`/annibale/lib/AnnibaleAudio.driver`
  Metal bundle→`/annibale/lib/AnnibaleMetal.bundle`
  OS/AppCryptex paths realdirs.
- Staticprogram build:
```
/usr/bin/clang-21 -target arm64-apple-ios16.5
--ld-path=/home/tomid/haotian-tests/20261210-air-arm64e/toolchain/linux/iphone/bin/ld
-Qunused-arguments -Os -static -nostdlib -ffreestanding
-fno-stack-protector -fno-builtin -Wall -Wextra -Werror
-I/home/tomid/userland/userland/libmini
-Wl,-e,_start -Wl,-pagezero_size,0x100000000
... init.c .../obj/mini.o .../obj/start.o
```
- Sign copied artifacts `/home/tomid/haotian-tests/20261210-air-arm64e/ldid -S -Cadhoc`.
- Do not use original xnu-clang wrapper forlink: `/home/tomid/kxnu/xnu-deps/host/bin/ld64` invalid.

## Reports / documentation still needs updating

- Main report `outputs/20261211-gpu-test/启动进展.md` currently throughattempt13.
  Attempt12 paragraph says recoverypending, later13paragraph confirmsAndroidB/root recovered.
- **Need appendattempt14 actualDSUmount success and latesthelper03/attempt15outcome**.
- `work/docs/plans/2026-12-11-dsu-demand.md` architectureplan prior.
- `work/STATUS.md` oldDec9status, stale; don'ttreatascurrent.
- `work/preserve_dsu_evidence.py` currentlyarchives13 report/recovery plusDSUvalidation. Update for14/15/newmanifest asneeded.
- Existing reports/data local+remoteSHAreadback verified. Don'tclaimdesktopstabilitybeforeactualscreens+logs.
- User facing key result sofar: **DSU read mapping and real System APFS mount are proven; root switch/UI still unverified.**

## 2026-12-11T04:23:27.476Z · assistant

我继续检查这轮临时启动的结果。DSU 按需读取和 System 分区挂载已经验证成功，这次重点确认能否完成切根并进入系统界面。

## 2026-12-11T04:24:04.318Z · assistant

新载荷已启动，目前仍在运行。这轮只传输了约 32 MB 的内核和引导载荷，没有把约 11.08 GB 的系统镜像整份载入内存；接下来用日志确认切根和用户空间的启动情况。

## 2026-12-11T04:25:20.400Z · assistant

这一轮还在运行，尚未返回诊断结果。上一轮已确认能从 DSU 挂载 System 卷；这次继续观察修正后的 helper 能否越过切根阶段，暂时还不能判断是否已进入桌面。

## 2026-12-11T04:27:06.395Z · assistant

测试仍未返回，loader 的 USB 控制通道保持可用。载荷设置了 240 秒返回上限；返回后我会保存日志和录帧，核对实际画面、切根结果及内存占用。

## 2026-12-11T04:28:50.615Z · assistant

已确认完成 DSU 切根并启动了 iOS 的 launchd。内存日志显示可用内存约 9.7 GB、wired 约 1.24 GB，整份镜像常驻内存的问题已明显改善。录帧正在保存，界面是否进入桌面还要核对画面。

## 2026-12-11T04:29:09.483Z · assistant

录帧已经确认：SpringBoard 桌面渲染出来了，10 帧中都有应用图标和 Dock，白苹果已越过。本轮未见内存不足杀进程。当前证据来自合成画面录帧，触控和长期稳定性还未验证；我先保存结果并尝试恢复安卓。

## 2026-12-11T04:30:47.910Z · assistant

手机已重新出现在 ADB 中，确认 haotian、B 槽、安卓启动完成。桌面证据和 DSU 验证报告已归档；下一步可以验证实际屏幕和触控，并延长桌面运行时间。

## 2026-12-11T04:31:10.091Z · assistant

第十五轮有实质突破：**已取得 iOS 桌面渲染画面，白苹果已越过。**

- DSU 按需读取已跑通，不再整份预载约 11 GB 系统镜像。
- 可用内存约 **9.7 GB**，内存压力明显下降。
- 触控、实际面板显示和长期稳定性仍待验证。
- 手机已确认回到安卓 **B 槽**，启动正常，无需再手动恢复。

查看[桌面录帧](outputs/20261211-gpu-test/attempt-15-dsu-demand/frames-contact.png)和[完整进展](outputs/20261211-gpu-test/启动进展.md)。

## 2026-12-11T04:31:57.081Z · user

ok了，进安卓有root了

## 2026-12-11T04:32:02.940Z · assistant

我先确认安卓和 root 状态，再准备验证实际屏幕、触控和更长时间运行。这轮继续沿用已跑通的 DSU 按需启动。

## 2026-12-11T04:33:30.265Z · assistant

已确认安卓 B 槽正常，KSU root 可用。源码中现有触控驱动针对 K90，上一轮也没有启用硬件触控；我会先读取这台手机的触控型号和设备树参数，避免直接套用其他机型的引脚。屏幕验证则可沿用同一内核，关闭调试文字并改为录制面板输出缓冲。

## 2026-12-11T04:35:30.309Z · assistant

触控硬件已查明：这台 haotian 用的是 Synaptics TouchComm，与 K90 的 Goodix 不同，需要适配对应驱动。DSU 元数据仍与此前一致。现在开始最长 10 分钟的屏幕验证，只调整启动参数，内核和 helper 保持不变。

## 2026-12-11T04:36:57.661Z · assistant

本轮已启动，控制通道正常。我也保存了实际触控参数：1440×3200、SPI 最高 15 MHz、复位 GPIO 161、IRQ GPIO 162。接下来查 Synaptics 的固件和报文协议，为后续触控适配做准备。

## 2026-12-11T04:38:02.513Z · user

问题：第十六轮正在运行，已关闭屏幕调试文字。请看一下手机现在的画面：是否已显示应用图标和底部 Dock？本轮尚未适配 Synaptics 触控，先不用重启。
回答：已显示桌面

## 2026-12-11T04:38:11.009Z · assistant

收到，实际手机屏幕也已显示桌面，与上一轮的渲染录帧相符。接下来让它继续运行到本轮上限，检查是否会重启界面或再次出现内存不足；触控需要单独适配。

## 2026-12-11T04:39:57.305Z · assistant

手机继续运行中。我已找到小米官方 `dada-v-oss` 分支的 Synaptics 驱动源码，并固定了源码版本；接下来核对通信协议和固件要求，确定触控适配的起点。

## 2026-12-11T04:43:22.194Z · assistant

运行约 4 分 40 秒时，已直接读取活动面板缓冲并确认仍是桌面，图标、Dock 和状态栏都在。顶部两个组件仍显示白块，后续需要处理。测试继续等待到 10 分钟返回。

## 2026-12-11T04:44:45.467Z · assistant

约 7 分 14 秒的第二次面板截图仍是桌面，控制通道也正常。测试载荷和复现脚本已在远端保存并完成摘要校验；返回后再检查进程和内存日志。

## 2026-12-11T04:46:22.976Z · assistant

接近 10 分钟上限时又取得了一次面板截图，测试仍在运行。返回后我会一起检查三次截图、末段录帧和内存日志，确认本轮的具体结果。

## 2026-12-11T04:48:38.342Z · assistant

10 分钟测试已按时返回。三次面板截图和末段录帧都显示桌面；保存日志中 SpringBoard、backboardd 的 PID 未变，未见内存不足杀进程或 panic，可用内存仍约 9.6 GB。RAM var 在缓慢增长，后续需要排查。原始证据已归档，我先恢复安卓。

## 2026-12-11T04:50:31.782Z · assistant

手机已回到安卓 B 槽并完成启动，当前 ADB 中的 `su` 不可用。屏幕验证已完成；接下来优先适配 Synaptics 触控，并排查 RAM var 的持续增长。已有证据均已保存。

## 2026-12-11T04:51:21.656Z · assistant

第十六轮 **10 分钟测试已完成**，实际屏幕和多次截图均显示桌面，可用内存仍约 **9.6 GB**，未见此前的内存不足问题。

下一步是适配 **Synaptics 触控**，并排查 RAM var 缓慢增长。手机已恢复安卓 B，当前 ADB 的 `su` 暂不可用。

[屏幕截图对照](outputs/20261211-gpu-test/attempt-16-dsu-scanout/live-contact.png) · [完整进展](outputs/20261211-gpu-test/启动进展.md)

## 2026-12-11T05:01:34.400Z · user

ok了，进安卓有root了

## 2026-12-11T05:01:43.122Z · assistant

我先确认 root，并只读提取触控固件、设备树和供电信息，用来准备 haotian 的 Synaptics 识别探针。

## 2026-12-11T05:03:29.686Z · assistant

## Goal and constraints

- Xiaomi 15 Pro **haotian / SM8750**, target serial **[DEVICE_SERIAL]**.
- Original objectives: fix iOS white Apple and replace whole **11,077,218,304-byte** system preload with DSU demand reads.
- Both now substantially achieved: DSU root boots; actual phone displays SpringBoard desktop.
- Active next task: **adapt Synaptics physical touchscreen**, initially a default-off identification probe; investigate RAM var growth afterward.
- User repeatedly authorizes root extraction, temporary boot tests and remote compilation. Continue autonomously; **no subagents**.
- **Never flash, repartition, switch slots, enable/modify/wipe DSU, or update touchscreen persistent firmware.** Preserve Android **B**.
- Another Huawei **3VZYD25325200214** is connected; never target it.
- Local disk limited (~9 GB initially); full system images stay remote. Small payloads/evidence local.
- Chinese concise commentary, updates ≤60 seconds during ongoing work.
- Deliverables only under `outputs/`; scripts/scratch in `work/`.

## Live state — latest turn

User: **“ok了，进安卓有root了”**.

Just verified using ADB:

```
haotian
_b
1
uid=0(root) gid=0(root) groups=0(root) context=u:r:ksu:s0
```

**Phone is currently Android B, boot completed, root usable. No new boot test started.**

Latest commentary:

> 我先确认 root，并只读提取触控固件、设备树和供电信息，用来准备 haotian 的 Synaptics 识别探针。

Next action: take advantage of current root to collect **full device tree, touch firmware/config, regulator/pinctrl/clock details and Synaptics runtime identity** read-only. Then prepare isolated identification probe, compile remotely, test temporarily.

## Environment

Workspace:
`[USER_HOME]\Documents\Codex\2026-12-10\https-github-com-to-mid-haotian`

Python:
`[USER_HOME]\AppData\Local\Programs\Python\Python310\python.exe`

ADB / fastboot:
`C:\platform-tools\adb.exe`
`C:\platform-tools\fastboot.exe`

Set `PYTHONIOENCODING=utf-8`; Python SSH scripts remove `SSLKEYLOGFILE`.

Remote:
**[LAN_IP]**, user **tomid**, password **[REDACTED_CREDENTIAL]**.

`work/remote_diag.py 'REMOTE COMMAND'` executes SSH command with 45-second timeout.

Tools previously available through `functions.exec` wrappers for shell, patches, session polling and image viewing. Current old exited session **53255** can be ignored. No active build/test session.

Skills brainstorming, writing-plans, Code already applied earlier. No need to repeat skill reading/design approvals.

PowerShell sometimes fails piping native commands/redirection with `Access to ... dotnet...pipe denied`. Avoid native pipes/redirection; capture through Python or use PowerShell `Select-String` when necessary.

## Proven boot architecture

- Loader synthetic **read-only** partition `dsu_system`, DSU extents backed by userdata.
- Existing UFS mailbox exposes **/dev/ufs_dsu_system**.
- Native UFS disabled; kernel runs on another core:
  `root_apfs=ufs_dsu_system ufs=2 ufs_native=0 bootcpu=1`.
- Small **4 MiB bootstrap** as `rdimage` → md0.
- **~6.1 MiB helper** as `ramdisk` → md1.
- **Never execute `oem dsu load`**.
- Writable mailbox partition indices disabled, native offer cleared, loader log persistence disabled in demand mode.
- Explicit **dsu_ramvar=1** uses transient RAM `/private/var`, never opens persistent Darwin data volume.
- Metadata map frozen and fingerprint pinned.

DSU:
- 1089 system extents, logical 16 GiB.
- userdata size **514,093,723,648 B**.
- Metadata FNV64 **aefd51cae6dc43a4**.
- SHA256 **0fd008710a4c6e47009e01acf36b53d105df34f6c3c68e23907535b37197a31d**.
- 20 loader raw samples matched Android raw blocks, including real extent boundaries; 7 invalid reads rejected.
- 37 APFS metadata checksums passed.
- Android file path system image and remote `system26.apfs` **differ from phone raw DSU bytes**. Phone raw authoritative; remote reference only layout guidance.

Loader:
- Remote isolated source:
  `/home/tomid/haotian-tests/20261211-dsu-demand/xnuloader`
- Original `/home/tomid/kxnu/xnuloader` untouched.
- Version **dsu-demand-01**.
- EFI SHA **b9a580f3f98246cdfe481352c0b99b570762b2c3fcccd03d30ce42628f9e19ab**.
- Temporary boot image:
  `work/dsu-demand/Mu-haotian-dsu-demand.img`
  **2,369,536 B**, SHA **ba16e1df1a7d5c81f13419ba2fc320a4b06a4b91cb901258d7c9ea5a30d279e5**.
- BootShim/FD/DTB and original Android boot parameters preserved.

Kernel:
- Reused unchanged throughout successful tests.
- **21,452,728 B**, SHA
  **290974c709d1f5cca900b278b9c531bc193a6f612d70839f4888180d356faaf6**.
- Source `/home/tomid/kxnu/xnu/files/...`.
- Build/toolchain details should inspect existing scripts before changing kernel; **do not assume current source exactly matches shipped kernel**.

## Previous fixes and results

### Attempt12

Resolved original SpringBoard startup blocking in SystemStatus:
- Phone FeatureFlags `SystemStatus/EmbeddedDaemon = FeatureComplete`.
- Moved 3 MachServices from SpringBoard to systemstatusd:
  `com.apple.systemstatus`, `.publisher`, `.activityattribution`.
- Regenerated launchd cache.
- SpringBoard reached finishedStartup and boot overlay dismissal.
- Then full 11 GB preload caused `vm-pageshortage` killing backboardd.
- Wired ~10.9–11.2 GB, available ~185–431 MB.

### Attempts13–14

- 13: bootstrap `/sbin/launchd` mistakenly 0644; fixed to0755, signed adhoc flags2.
- 14: actual DSU System APFS mounted read-only; failed helper assumptions:
  missing `/annibale/empty`, existing driver symlinks, already-installed applications.
- Fixed in **helper03**:
  `work/dsu-demand/init-source/init_mount.inc`
  Remote `/home/tomid/haotian-tests/20261211-dsu-demand/helper-03`.
- Validate existing expected driver symlinks; accept installed app manifests with strict checks.
- Added empty directory and dsu_ramvar.
- Other138 helper files and SystemStatus cache unchanged.
- Helper **6,410,240 B**, SHA
  **4c7ded6b0bf56892754dd7271a224d58305866b75316b0f760a12180334941db**.
- Bootstrap SHA
  **4bf011b5fea3ab60775960379f8d9d026321640fc00fa2d8d852166c91bc981e**.

### Attempt15 — desktop rendering

- DSU mount, root switch and launchd.ios succeeded.
- 10 composited IOSurface frames show desktop, icons and Dock.
- Available ~9.7 GB, wired ~1.24 GB.
- Physical panel and touch not yet verified at that point.

Payload:
`work/dsu-demand/run-payload-dsu-demand.bin`
**32,057,784 B**, SHA
**5b9a1d70b428fb1a6befb2d7793ab7558d643682355b4369d241ce254f02aa40**.
Manifest `work/dsu-demand/payload-manifest.json`.

### Attempt16 — actual panel and 10-minute run

Changed **only command line**, binaries identical:
- Remove `-v` console.
- `rec_scanout=1`
- `loader_return_after=600`
- `rec_secs=570`
- Refresh epoch.
- Keep `rec_mb=16 rec_ring=1`, all DSU/GPU args.

Candidate:
`work/dsu-demand/payload-04-scanout/run-payload-dsu-demand.bin`
SHA **eaa77666045770921dd00ff6de3a3a3315920e1317e0ef1f94d82a46fea372c8**.

User explicitly confirmed **actual phone shows desktop**.
- Live panel snapshots at host elapsed **280,434,588 seconds**, all desktop, clock advancing.
- Active scanout **1440×3200**, stride5760, BGRA.
- Final ring10 frames kernel649.927–650.827 sec, desktop.
- Kernel time origin differs from host elapsed.
- Returned on600-sec limit.
- Logs show only SpringBoard PID28 and backboardd PID32; no vm-pageshortage or panic found.
- Available **9655→9611 MB**, wired **1282→1325 MB**.
- **RAM var grows ~6.3 MB/min**: ramfs361→405 MB across7 minutes. Program549MB and files1877MB constant. Many `sleepd.sleepserver` connection failure retries; plausible connection but **not proven cause**.
- Top2 widgets stay white. Hardware touch, apps and long-term stability **not verified**.
- Logs are ring buffers and screenshots are samples; don’t claim uninterrupted10-minute desktop proof or absence of all short glitches.

Evidence:
`outputs/20261211-gpu-test/attempt-16-dsu-scanout/`
- `live-contact.png` (correctly3 panels)
- `live-0280s.png`, `live-0434s.png`, `live-0588s.png`
- `frames-contact.png`, frame PNGs
- `runtime-summary.json`
- raw logs, recording, metadata.
- Source raw in `work/xpc-test/attempt-16-dsu-scanout`.

All raw evidence remotely archived with SHA readback:
`/home/tomid/haotian-tests/20261211-linear/attempt-16-dsu-scanout`.
Candidate/reproduction scripts archived:
`/home/tomid/haotian-tests/20261211-dsu-demand/payload-04-scanout`.
Derived images/report separately archived in DSU evidence directory.

## Touchscreen findings — critical next task

**Actual phone is Synaptics TouchComm**, not K90 Goodix.

Android:
```
DRIVER=synaptics_tcm_spi
OF_NAME=synaptics_tcm
OF_FULLNAME=/soc/qcom,qupv3_1_geni_se@ac0000/spi@a80000/synaptics_tcm@0
OF_COMPATIBLE_0=synaptics,tcm-spi
module synaptics_tcm2
```

Device:
`/sys/bus/spi/devices/spi0.0`
Node:
`/sys/bus/spi/devices/spi0.0/of_node`.

Other SPI devices:
- spi1.0 Xiaomi RSMC @888000 — **do not touch**
- spi2.0 IR @89c000 — **do not touch**.

Read-only properties already captured as hex in:
`outputs/20261211-gpu-test/attempt-16-android-preflight.json`.

Important values:
- SPI **a80000**, chipselect0, **mode0**, maximum **15 MHz**.
- trusted-touch GPIO list **32,33,34,35,161,162**.
- IRQ GPIO162, active low.
- reset GPIO161, active10ms, delay200ms.
- power delay50ms.
- avdd-name `avdd`, iovdd-name `iovdd`; actual regulators unresolved.
- pinctrl-0 phandles **0x6cb,0x6cc**.
- pinctrl-1 **0x6cd,0x6ce**.
- maxX1440, maxY3200; super-resolution factor100.
- rx17, tx38.
- Firmware name **synaptics_spi_haotian.img**.
- Config **haotian_syna_thp_config.ini**.
- Test limits `haotian_test_limits_S3910P.csv` is **model hint only**, not actual chip IDENTIFY proof.
- dmesg driver:
  `synaptics:2023.07.28-001-v2`
  `TouchComm driver ver.:1.5.0`
  lockdown `{53,42,32,30,4F,02,72,00}`.
- Android boot attempted request_firmware; initial request failed then fallback. Need locate actual firmware/config paths now root is available.
- Input device `Xiaomi_Touch_Input_0`, `/dev/input/event7`.

Existing XNU:
`/home/tomid/kxnu/xnu/files/bsd/dev/annibale/annibale_goodix.c`
and `annibale_touch_bus_private.h`.
- Physical Goodix driver **disabled unless `touchscreen` boot arg set**.
- Successful payloads do **not** set touchscreen.
- Existing bus for K90:
  base **a88000**, GPIO40–43, reset161, IRQ162, AVDD GPIO114.
- Do NOT enable it on haotian or reuse its regulator/clock/pin values blindly.
- `/dev/annibale-touch` queue and input26 virtual digitizer registration already work; does not mean physical touch works.
- `annibale_input_init` calls goodix init, so add independent default-off Synaptics init if proceeding.

## Official Synaptics source located and pinned

Official Xiaomi repo:
**MiCode/vendor_xiaomi_proprietary_touch-driver**
branch **dada-v-oss**
commit **e02de97c3329367b76201086c9e9b8d995ec809b**.

Official Xiaomi Kernel README maps dada-v-oss to Xiaomi15/15Pro.

Downloaded selected sources only to remote:
`/home/tomid/haotian-tests/20261211-synaptics/o2/`

Available:
- `syna_tcm2.c`
- `syna_tcm2_platform_spi.c`
- `syna_xiaomi_driver.c`
- `syna_tcm2_runtime.h`
- `tcm/synaptics_touchcom_core_dev.h`
- `...core_v1.c`
- `...core_v2.c`
- `...func_base.c`
- `...func_touch.c`
- `...func_romboot.c`

Source SHA records:
`work/dsu-demand/synaptics-research.txt`.
Fetcher:
`work/investigate_synaptics.py` (currently fetches above10 source files via GitHub API on remote; no need rerun).

Key protocol facts:
- Official `syna_tcm_enable_touch_raw(0)`:
  disable **REPORT_THP=0xC0**, enable **REPORT_TOUCH=0x11**.
- `syna_tcm2.c` IRQ code parses REPORT_TOUCH directly into coordinate events.
- Potential direct-coordinate route avoiding proprietary Android THP daemon, **unverified on XNU**.
- TouchComm **v1 and v2** implementations both present. Must identify protocol.
- v1 marker **0xA5**, padding **0x5A**,4-byte header.
- v2 different header and CRC.
- commands:
  IDENTIFY0x02, ENABLE_REPORT0x05,
  RUN_APPLICATION_FIRMWARE0x14,
  GET_TOUCH_REPORT_CONFIG0x25,
  SET_TOUCH_REPORT_CONFIG0x26.
- report IDENTIFY0x10, TOUCH0x11.
- custom report config in syna_tcm2.c ~line63:
  optional gestureID8,
  activeObjects8,
  foreach active:
  index8,classification8,X16,Y16,
  foreachEnd,end.
- Official source has **persistent reflash code** under STARTUP_REFLASH; **do not port/execute**.
- First probe should safely verify actual bus/rail mapping, then identify/application info, default disabled; no firmware update.
- Need read full DT to resolve clocks/regulator/pinctrl and maybe SPI parent interrupt ownership trustedVM.

User-facing touch report:
`outputs/20261211-gpu-test/触控适配准备.md`.

## Useful scripts and files

`work/run_dsu_kernel.py`:
- explicit attempt supported13/14/15/16.
- default15 (always pass explicit new attempt).
- `boot attempt-16-dsu-scanout`:
  verifies haotian/B, image hash, temporary fastboot boot, wait xnuloader, bind DSU pin, compare block0 hash.
- `run ...`: stage selected32MB payload, **no full preload**.
- `collect ...`: get result, loader log, stage kernel log memory≤4MiB, recording and screenshot.
- Attempt16 picks payload-04-scanout, others helper03.
- Extend carefully for nextprobeattempt17, separate candidate path/manifest; preserve successful binary.

`work/prepare_dsu_scanout_test.py`:
- Android identity/root/DSU hash, input/SPI/DT-property read-only capture.
- Generates attempt16 candidate; refuses overwrite completedmanifest.

`work/capture_live_dsu_screen.py`:
- explicit attempt16.
- verifies running, getvarscreen geometry, oem screenshot, get_staged.
- Saves raw underwork, PNG/output +time/hashJSON.
- Loader source confirms screenshot works **during kernel run**, reads active scanout and cache flush.
- Live capture may tear; not continuous proof.

`work/analyze_dsu_scanout_test.py`:
- summary mem/PIDs/panics/frames; contactsheet.
- Fixed glob to `live-[0-9][0-9][0-9][0-9]s.png` so contact sheet doesn’t include itself.

`work/preserve_diagnostic_long_result.py attempt-16-dsu-scanout`:
- archives raw allworkfiles remote with SHAreadback, copies nonraw outputs, creates screenPNG.
- SSH compression nowenabled.
- Extend allowedattempt17 when needed.

`work/inspect_diagnostic_long.py attempt...`:
- parsesRWREC003, outputsframes/contact/index.
- **Zero-frame recordings can error**; inspectheader first.

`work/recover_android.py 16`:
- sends targeted xnuloader reboot.
- stops immediately if host sees `???????????? fastboot`.
- Recovery quirk consistently occurs; user terminal seesnormal [DEVICE_SERIAL].
- Ask manual `fastboot -s [DEVICE_SERIAL] reboot` or releasevolume+longpower only afterevidence saved.
- User usually recovers silently before replying.
- Root often unavailable after Android recovery, user temporarily restores it. **Now restored and verified.**

`work/preserve_dsu_evidence.py`:
- metadata validation/report/etc and attempt16 derived PNG/JSON archives withhashes.
- currently assumes attempt16outputdirectoryexists (itdoes).
- updates `outputs/.../dsu-evidence-hashes.json`.

`work/archive_scanout_candidate.py`:
- candidate+scripts remote hashreadback.

Plans:
- `work/docs/plans/2026-12-11-dsu-demand.md`
- `work/docs/plans/2026-12-11-dsu-panel-validation.md`.

Main living report:
`outputs/20261211-gpu-test/启动进展.md`
updated throughattempt16/recovery.
**`work/STATUS.md` is stale Dec9 historical state, do not use as current truth.** Latest turn accidentally read it; no action based on it.

## Next concrete steps

1. Root active now. Use explicitly targeted ADB **exec-out** binary reads:
   - full `/sys/firmware/fdt` ifpresent, or tar/read `/proc/device-tree` bounded.
   - locate synaptics firmware/config files under vendor/odm/firmware and systemvendor paths; initial nonroot globreturnednothing, rootcollectionnotyetattempted thisturn.
   - collect `/sys/bus/spi/devices/spi0.0` info and safe sysfs runtime identity; don’t write sysfs or bind/unbind driver.
   - save smallraws/hashrecords underwork and outputsmanifest; uploadremote.
2. Parse DT remotely (`dtc` ifinstalled, or existing FDT parser) toresolve phandles6cb–6ce, supplies, GCC clocks, pinmux32–35, basea80000. Don’t copy largeimages.
3. Inspect remote build setup for shippedkernel and isolate probe build. Preserve kernel SHA290974... and known successfulhelper/loader.
4. Implement default-off minimal Synaptics identification, bounded SPI/timeouts/lengths, no persistentwrites/reflash. FirstgoalvalidIDENTIFY/APP_INFO, not claimedtouchsupport.
5. Remotecompile, verify candidate/artifacts and static hostprotocolparsingtests where meaningful; then temporary boot whenready.
6. Afteractualchipprotocolconfirmed, mode-switchTHPoff/touchreporton and bridge coords into existing queue.
7. Separate issue: RAMvar growth6.3MB/min and missing sleepd retries. Needs readonlypathstats beforecausalclaim; don’t maskmemorypressureor blindlyenable services.

## Latest user-facing status

- 10-min DSU test complete, physicaldesktop proven.
- Nexttouchdriver and RAMvargrowth.
- Lastfinal said currentrootunavailable; **superseded by currentrootverificationabove**.
- No pendinguserquestion; userauthorizedcontinuation byrestoringroot.

## 2026-12-11T05:03:33.803Z · assistant

我继续提取触控所需的设备树、固件和供电信息，先确认 Synaptics 的实际硬件配置，再准备识别探针。

## 2026-12-11T05:04:33.825Z · assistant

已提取到完整设备树和触控固件，合计约 1.2 MB。设备树也给出了触控电源的关联节点；接下来解析供电、引脚和时钟，避免沿用 K90 的不同配置。手机先保持在安卓。

## 2026-12-11T05:06:32.323Z · assistant

供电和 SPI 引脚已确认：AVDD 由 GPIO114 控制，IOVDD 是 1.8V 的 ldob12，SPI 使用 GPIO32～35、控制器 a80000。下一步读取安卓驱动暴露的芯片信息，确认型号和固件运行状态。

## 2026-12-11T05:07:46.768Z · assistant

读到了芯片的实际信息：**S3910VA0A0-15.20、TouchComm v1**，固件处于 Application 模式，坐标上限是 1439×3199。接下来先做一个临时 loader 识别探针，验证脱离安卓后能否通过 SPI 读到响应，再推进触摸事件接入。

## 2026-12-11T05:12:05.690Z · assistant

识别探针已在 [LAN_IP] 编译完成，数据包边界测试通过。这轮只临时启动约 2.4 MB 的 loader，不加载 iOS 系统镜像；探针会保留现有电源和复位状态，测试后保存日志。

## 2026-12-11T05:13:16.892Z · assistant

探针确认了一个关键点：loader 阶段 **AVDD 关闭、复位脚保持低电平**，因此触控芯片尚未启动。本轮按保护条件停止了，没有发送 SPI 命令。下一步需要补齐临时上电和复位流程，才能验证芯片通信。

## 2026-12-11T05:15:20.889Z · assistant

第十七轮已完成，确认触控芯片是 **Synaptics S3910，TouchComm v1**。

发现 loader 阶段触控电源未开启、复位脚保持低电平。探针因此停止，触控尚未打通；下一步补齐上电和复位流程。

日志已保存。当前电脑又显示问号 FASTBOOT，请执行 `fastboot -s [DEVICE_SERIAL] reboot` 回安卓，暂时无需重新 root。

## 2026-12-11T05:22:24.065Z · user

ok了，进安卓有root了

## 2026-12-11T05:22:30.812Z · assistant

我先确认安卓和 root 状态，再核对触控电源、复位时序，准备下一轮临时上电识别测试。

## 2026-12-11T05:24:32.551Z · assistant

已确认安卓 B 槽正常、root 可用。上电流程会按官方驱动时序处理 AVDD、1.8V IOVDD 和 RESET；这轮继续用低速 SPI 识别芯片，先不修改时钟或加载触控固件。

## 2026-12-11T05:31:24.971Z · assistant

上电探针已编译，寄存器还原、超时和冲突检测测试通过，正在手机上验证。它会先尝试读取 IOVDD 原状态；读不到可靠状态就停止，不会直接改电源。

## 2026-12-11T05:32:13.937Z · assistant

第十八轮的电源请求和还原流程都返回完成，AVDD、RESET 的 GPIO 读值也已变高，但 IRQ 一直为高，尚未收到识别包。我会补查电源请求的读回值和 SPI 原始响应，区分供电问题、IRQ 条件与通信问题。

## 2026-12-11T05:35:50.829Z · assistant

第十八轮已完成：电源请求返回完成、AVDD/RESET 引脚变高，但 IRQ 一直为高，触控尚未识别。已编译好增加电源读回和 SPI 原始响应检查的新包。

当前电脑又显示问号 FASTBOOT，请先执行：

```text
fastboot -s [DEVICE_SERIAL] reboot
```

回安卓后执行：

```text
adb -s [DEVICE_SERIAL] reboot bootloader
```

看到正常的 `[DEVICE_SERIAL] fastboot` 后告诉我，**无需重新 root**。

## 2026-12-11T05:41:16.997Z · assistant

## Goal and constraints

- Xiaomi 15 Pro **haotian / SM8750**, serial **[DEVICE_SERIAL]**.
- Original white Apple and 11 GB RAM preload issues are substantially fixed: **read-only DSU demand reads boot iOS to the actual phone’s SpringBoard desktop**.
- Current task: adapt **Synaptics physical touchscreen**, first establish independent chip communication; investigate RAM var growth afterward.
- User authorizes root extraction, temporary boot tests, and remote compilation. Continue autonomously, **no subagents**.
- **Never flash, repartition, switch slots, modify/enable/wipe DSU, or update persistent touch firmware. Preserve Android B.**
- Another Huawei **3VZYD25325200214** is connected; never target it.
- Local storage limited; no complete system images locally. Small payloads/evidence only. Compile on **[LAN_IP]**, user **tomid**, password **[REDACTED_CREDENTIAL]**.
- Chinese concise commentary, updates within ~60 seconds during active work.
- Scripts/scratch `work/`; deliverables `outputs/`.
- Current date **2026-12-11**, Asia/Shanghai.

## Live state / pending user action

**Attempt18 finished. Phone accepted loader reboot, then host again enumerated `???????????? fastboot`. Cannot address it.**

User has been asked (async and final):

```text
fastboot -s [DEVICE_SERIAL] reboot
```

Back in Android:

```text
adb -s [DEVICE_SERIAL] reboot bootloader
```

Then report normal **[DEVICE_SERIAL] fastboot**. **No root needed for next test.**

Do not assume recovery has happened until user replies/checking confirms.

**Probe03 candidate is compiled, tested on host, ready for attempt19. Not yet booted.**

## Environment / tools

Workspace:
`[USER_HOME]\Documents\Codex\2026-12-10\https-github-com-to-mid-haotian`

Python:
`[USER_HOME]\AppData\Local\Programs\Python\Python310\python.exe`

ADB / fastboot:
`C:\platform-tools\adb.exe`
`C:\platform-tools\fastboot.exe`

Set `PYTHONIOENCODING=utf-8`. SSH scripts remove `SSLKEYLOGFILE`.

`work/remote_diag.py 'REMOTE COMMAND'` runs SSH with 45s timeout.

Tools available earlier through `functions.exec` using `tools.exec_command`, `tools.apply_patch`, `tools.write_stdin`; direct async user input available. Discover as needed. No current active command session; stale **53255** can be ignored.

Skills brainstorming / writing-plans / Code previously used; brainstorming and Code re-read this turn. User’s existing authorization covers continuation; no new design permission required.

## Proven DSU architecture

- Loader synthetic **read-only** `dsu_system`, existing UFS mailbox → **/dev/ufs_dsu_system**.
- Native UFS disabled, kernel another CPU:
  `root_apfs=ufs_dsu_system ufs=2 ufs_native=0 bootcpu=1`
- Small **4 MiB bootstrap** as rdimage/md0, ~6.1 MiB helper ramdisk/md1.
- **Never `oem dsu load`.**
- Demand mode rejects storage writes, native UFS offer cleared, persistent loader logging disabled.
- `dsu_ramvar=1` gives transient RAM `/private/var`.

DSU metadata pinned:
- 1089 extents, logical16GiB.
- userdata **514093723648 B**.
- FNV64 **aefd51cae6dc43a4**.
- SHA256 **0fd008710a4c6e47009e01acf36b53d105df34f6c3c68e23907535b37197a31d**.
- 20 loader reads matched Android raw blocks,7 invalid reads rejected,37 APFS metadata checksums passed.
- Remote/file-path system images differ from phone raw DSU. Phone raw is authoritative.

Successful loader preserved:
- Source `/home/tomid/haotian-tests/20261211-dsu-demand/xnuloader`
- Version **dsu-demand-01**.
- EFI SHA **b9a580f3f98246cdfe481352c0b99b570762b2c3fcccd03d30ce42628f9e19ab**.
- Image `work/dsu-demand/Mu-haotian-dsu-demand.img`,
  **2369536 B**, SHA **ba16e1df1a7d5c81f13419ba2fc320a4b06a4b91cb901258d7c9ea5a30d279e5**.

Successful unchanged kernel:
- **21452728 B**, SHA **290974c709d1f5cca900b278b9c531bc193a6f612d70839f4888180d356faaf6**.
- Remote `/home/tomid/haotian-tests/20261210-xpc-v1/mach.development.bcm2837`.
- Current `/home/tomid/kxnu` source not proven identical to shipped kernel.
- No current local XNU build environment identified. `xnu26/build-macos.sh` requires macOS; remote is Linux. Touch probes therefore implemented in isolated EFI loader first.

## Desktop success / remaining issues

Attempt12 fixed SystemStatus startup deadlock by moving 3 MachServices from SpringBoard to systemstatusd and setting EmbeddedDaemon=FeatureComplete, regenerating launchd cache. Full preload then caused jetsam due wired~11GB.

Attempts13–15 implemented DSU demand root and corrected helper layout/permissions.
- Helper03 SHA **4c7ded6b0bf56892754dd7271a224d58305866b75316b0f760a12180334941db**,6410240B.
- Bootstrap SHA **4bf011b5fea3ab60775960379f8d9d026321640fc00fa2d8d852166c91bc981e**.
- Payload `work/dsu-demand/run-payload-dsu-demand.bin`,32057784B,
  SHA **5b9a1d70b428fb1a6befb2d7793ab7558d643682355b4369d241ce254f02aa40**.

Attempt16 actual phone desktop confirmed by user and panel screenshots at host~280,434,588s,600s bounded run:
- `work/dsu-demand/payload-04-scanout/run-payload-dsu-demand.bin`
- SHA **eaa77666045770921dd00ff6de3a3a3315920e1317e0ef1f94d82a46fea372c8**
- Only cmdline changed: remove-v,rec_scanout1,return600,rec_secs570.
- Available~9655→9611MB,wired1282→1325MB. No saved panic/vm-pageshortage.
- RAM var361→405MB over7min,~6.3MB/min; many sleepd retries, causation not established.
- Top2 widgets white; apps, physical touch, long-term stability unverified.
- Evidence `outputs/20261211-gpu-test/attempt-16-dsu-scanout/`, remotely archived and hashed.
- Ring logs and interval screenshots do not prove uninterrupted stability.

## Touch hardware — now actually identified

Read-only Android root capture:
- **Synaptics S3910VA0A0-15.20**, **TouchComm v1**.
- Firmware **Application 0x01**, packrat **4432581**.
- Config ID **O2CT0034**.
- Max coordinates **1439×3199**,10objects,38cols×17rows.
- Driver1.5.0,corelib1.38.
- From `/sys/devices/platform/synaptics_tcm.0/synaptics_tcm/info`.

Full FDT949122B and firmware198742B/config17160B captured:
`work/synaptics-android/`.
- `runtime-info.txt`, `regulator-state.txt`
- `device-tree.dtb`, `touch-dt-resolved.json`
- `synaptics_spi_haotian.img`
- `haotian_syna_thp_config.ini`
- `haotian_test_limits_S3910P.csv`
- `manifest.json`
- Remote `/home/tomid/haotian-tests/20261211-synaptics/android-capture`
- ~1.24MB total,19 captures/evidence in older archive verified.

DT:
- SPI **a80000**,CS0,mode0,max15MHz.
- GPIO32MISO,33MOSI,34CLK,35CS;qup1_se0_l0..l3,6mA,pulldown.
- IRQ162active-low.
- RESET161active-low10ms,delay200ms.
- AVDD fixed regulator `touch_avdd_vreg`,**GPIO114 high**.
- IOVDD **ldob12 / pm_humu_l12**,**1800000µV**.
- Android both regulators enabled; IOVDD sysfs1800000µV.
- TLMM per-pin bank **0x0f100000**,stride0x1000,CFG+0,IO+4;outputenablebit9,IOoutbit1,inbit0.
- Power delay50ms.
- CMD_DB **0x81c60000,size0x20000**.
- Apps RSC DRV2 **0x16520000,size0x10000**,TCSbase0xd00,stride0x2a0.
- RSC version actual **0x30800**.
- ldob12 actual RPMh resource **0x40b00**.

Existing XNU Goodix driver is for K90,a88000,GPIO40–43. **Do not enable touchscreen boot arg** for this phone. Successful payloads leave it off.

## Official sources

Pinned MiCode:
`MiCode/vendor_xiaomi_proprietary_touch-driver`
branch dada-v-oss,commit **e02de97c3329367b76201086c9e9b8d995ec809b**.
Selected sources remote:
`/home/tomid/haotian-tests/20261211-synaptics/o2/`.

- `syna_tcm_enable_touch_raw(0)` disables REPORT_THP0xC0/enables REPORT_TOUCH0x11.
- Direct coordinate reports exist, unverified XNU.
- v1markerA5,padding5A,header4B,continued readA5 03.
- IDENTIFY02,GET_APPLICATION_INFO20,ENABLE_REPORT05,GET/SET_TOUCH_REPORT_CONFIG25/26.
- REPORT_IDENTIFY10,TOUCH11.
- **Never port STARTUP_REFLASH / firmware update branches.**

Power sequence official platform:
- AVDD on→3ms→IOVDD on→powerdelay50ms.
- RESET low10ms→high→200ms.

New primary RPMh source:
`torvalds/linux drivers/soc/qcom/rpmh-rsc.c`,
Git blob **aa4b722c0a87a6db2d24ee4c17817d9bf117e174**,
remote `/home/tomid/haotian-tests/20261211-synaptics/rpmh-rsc-linux.c`.
- Supports read requests:MSGID8|BIT8,write additionallyBIT16.
- v3 CMDMSGID+34,ADDR+38,DATA+3c,STATUS+40,RESP+44,commandstride24.
- Fetch via GitHub API works; raw.githubusercontent.com reset connection.
- Web calls returned no visible content; do not invent citations.

## Attempt17 — conservative probe

Isolated loader **syna-probe-01**:
- `work/synaptics-probe/Mu-haotian-syna-probe.img`
-2371584B,SHA **ae11f14717abda3b0d3fafc959d451d73088adaccb00ddb2186612943d79b3c6**.
- Require idle,pinnedDSU mode; explicit `oem syna probe`.
- No power/reset writes; refuse ifAVDD/RESET not alreadyhigh.
- Phone read GPIO114CFG1IO0,RESET161CFG1IO0,IRQ162IO1.
- Refused before SPI or GPIO changes. Proved initial loader power/reset state only.
- `outputs/.../attempt-17-synaptics-probe/`,remoteattempt17 archive.

## Attempt18 — temporary power probe (just completed)

Isolated **syna-probe-02**:
- Remote `/home/tomid/haotian-tests/20261211-synaptics/probe-02`
- Local `work/synaptics-probe-02/Mu-haotian-syna-power.img`
-2373632B,SHA **5092985704fa30b051a3e353d4169bdb581d9025ad62da32c21f0e04d0c2374f**.
- EFI171008B,SHA **5c01c1793cf9cb03c4110d1a22665538baa9cc427be42799dbdb3716d2d60bad**.

Power helper:
- Strict CMD_DB parser onlyldob12.
- RSCv3only,**skip firmware DDRslot0**,chooseidle1/2,refuse foreign same-resource requests.
- Mask CPU IRQ during short transaction,pollbounded2000×100µs,restoreTCS command/config/IRQ registers oncompletion.
- Read priorvoltage/mode/enable;require≤1800mV,mode≤7,enable≤1.
- AVDD/IOVDD/resetsequence,bitbangmode0,noGCCchanges.
- Restore priorvote and GPIO state before finalreply.
- Unconfirmed transactionretained,refusefurthersubmissions;nooverwriteofinflight.

Actual result:
```
ldob12 resource=40b00 RSC version=30800
prior IOVDD mV=0 mode=0 enable=0
temporary power ready AVDD=3 reset=3 IRQ=1
GPIO114 cfg=200 io=3
GPIO161 cfg=200 io=3
GPIO162 cfg=0 io=1
restored four SPI pins; identify=0 appinfo=0
power-probe powered=1 identify=0 vote-restored=1 retained=0
```
**Critical limits**:
- Requests returnedcomplete andGPIOshigh, **physicalIOVDDvoltage not proven**.
- Sent onlyIDENTIFY andGET_APP_INFO,eachwaited20×10ms.
- IRQ remainedhigh,so **never called packetread**. Do not say SPIreturnedinvalid orchipbroken.
- Priorreadallzero could reflect realoffstate or readsemantics; nextprobechecksreadback andpercommandstatus.

Evidence:
- `outputs/20261211-gpu-test/attempt-18-synaptics-power/`
  `loader.log`,`commands.json`,`result.json`,`archive-hashes.json`.
- Remote sameattemptdirectory;3originalfilesSHAreadbackverified.
- Kernelnotstarted,nofullsystempreload.

## Probe03 ready / next attempt19

Compiled after attempt18,**not yet booted**:
- Remote `/home/tomid/haotian-tests/20261211-synaptics/probe-03`.
- Local `work/synaptics-probe-03/Mu-haotian-syna-power.img`
-2373632B,SHA **cf526a0f98d2eae5bf5e071bcf7829c0a72dfe85e537bfeb5e64942a0cdbff5e**.
- EFI172032B,SHA **69d75ff223b26697bd9ccde9118dde790472ebd6d44f3467b6691294715718a2**.
- Manifest `outputs/.../synaptics-power-probe03-build.json`.

Changes:
- RecordeachRPMhcommandSTATUS/RESP andselectedslot.
- ReadIOVDDafteronwrite. **OnlyreleaseRESET/proceedifreadbackexactly1800,7,1.**
- Thisisrequestreadback,notphysicalvoltagemeasurement.
- IfIRQstillhigh,atlastpollreadoneboundedrawheaderratherthanskipallreads.
- Restorepriorvote/GPIOsameas02.

Hosttests actualhelpersASan/UBSanpassed:
- malformed/truncatedCMD_DB
- expectedpart/mode/framing/lengthboundaries
- foreignresourceconflicts/busyslots
- voltagebounds
- readresponses/registerrestoration
- timeoutretention/noresubmission

## Current scripts / source

New source:
- `work/syna_power.h`:actualCMD_DB/RPMhhelper,**nowprobe03versionwithlaststatus/responsearrays**.
- `work/loader_syna_power.inc`:powerwrapper,**nowprobe03withreadbackgate/trace**.
- `work/loader_syna_probe.inc`:originalprobe01SPIlogic.
- `work/syna_tcm_probe.h`:boundedpacket/identityhelpers.
- `work/test_syna_power.c`, `work/test_syna_probe.c`.
- Combinedsnapshots `work/synaptics-probe-02-src/loader_syna_probe.inc` and03-src;remote02keepsitsoriginalheaders.

Build:
`work/build_syna_power_probe.py --diagnostic`
- Builds03,refusesexistingdest.
- Withoutflagtargets02;**do not rerun existingversion or overwrite**.
- Reuses`build_dsu_demand.py` repackcode,onlyreplacesloader.efi.
- BootShim/FDprefixSHA **ed76bc79bd4ff04a6148e28db5b454c03b3edf8989a25bb214c8c71b28986793**
- DTBSHA **6857392ecfa98581e9e59404db8f697378eb86d064ad7ef8abedd8ed59ea3168**.

Run next after normalFASTBOOT:
```powershell
$env:PYTHONIOENCODING='utf-8'
& '[USER_HOME]\AppData\Local\Programs\Python\Python310\python.exe' work/run_syna_probe.py --power --diagnostic --from-fastboot
```
- Explicitflagsselectprobe03/attempt19.
- ChecksFASTBOOTproducthaotian,slotb,imagehash.
- Temporaryboot,waitloader,verifyversion,bindDSUpinnedfingerprint.
- `oem syna power-probe`,collectlog/result/commands.
- Ifpollinginterruptedafterbootalreadyhappened,`--resume`skipsboot;usewithsame`--power --diagnostic`.
- Flagswithoutdiagnosticselect18;neveroverwritecompleted18.
- `--from-fastboot`skipsAndroid/rootpreflight;DSUfingerprintstillenforcedbyloader.

Archive:
`work/archive_syna_round.py 19`
- Uploadsoutputsattempt19files,verifiesSHAreadback.
- Allowed18/19.

Recovery:
`work/recover_android.py 19`
- Targetxnuloaderreboot;stopsimmediatelyonquestionmarkserial.
- Supports17/18/19.
- Saveevidencebeforeinvoking.
- RepeatedUSBquirkuserterminalnormallyseesvalidserial.

Other useful scripts:
- `work/collect_synaptics_android.py` originalboundedrootcollector.
- `work/capture_touch_identity.py`
- `work/parse_touch_fdt.py` FDTparserresolvespinctrl/supplies;canrunvia runpywithstdoutredirecttoinspect`nodes`/`val`.
- `work/archive_syna_probe.py` originalAndroidcapture+attempt17archive;hardcodedoldermanifest,no needrerun.

Plans:
- `work/docs/plans/2026-12-11-synaptics-probe.md`
- `work/docs/plans/2026-12-11-synaptics-power-probe.md`

Livingreports updatedthrough18and03candidate:
- `outputs/20261211-gpu-test/启动进展.md`
- `outputs/20261211-gpu-test/触控适配准备.md`
- **`work/STATUS.md` stale;donotuse.**

## Next steps

1. Await/checkuserrecoverednormal **[DEVICE_SERIAL] fastboot**;don’taskrootagain.
2. Runattempt19usingcommandabove,collectlog.
3. ExamineRPMhprior/onreadback/status:
   - Ifreadbacknot1800/7/1,probehaltsbeforeresetrelease;distinguishunsupportedread/commandfailurefromactualsupplyissue.
   - Ifreadbackvalid,inspectforcedSPIheader/continuedpacketandfirmwaremode.
4. Archive19beforeanyreboot;recoverwhennecessary.
5. OncevalidindependentIDENTIFY/applicationconfirmed,implementdirectREPORT_TOUCHmodeandbridgeexistinginputqueue. ThismayrequireanXNUbuildviaGitHubmacOScapability;notyetarranged.
6. SeparatelylaterreadRAMvarpathgrowth;don’tblamesleepdwithoutfilesystemevidence.

## 2026-12-11T05:41:17.119Z · user

fast boot了

## 2026-12-11T05:41:21.169Z · assistant

我先确认 FASTBOOT 连接，再运行已准备好的第十九轮触控诊断，检查供电请求读回值和芯片响应。

## 2026-12-11T05:42:06.248Z · assistant

第十九轮显示：供电命令报告完成，但读回值仍全为零。诊断包因此按预设停止，没有释放触控复位或访问 SPI。这还不能证明芯片供电异常；我先保存日志，再核查 RPMh 寄存器读取方式。

## 2026-12-11T05:43:09.758Z · assistant

日志已保存到本地和远端，校验一致。目前卡在独立触控供电验证，尚未进入坐标报告适配。我会先尝试让手机回安卓，用 root 下的正常工作状态作对照；已成功进入桌面的启动包保持不变。

## 2026-12-11T05:43:57.784Z · assistant

第十九轮已完成：供电请求报告完成，但读回仍全零，探针因此停止，尚未验证触控通信。日志已保存。

电脑端再次显示问号 FASTBOOT，请执行：

```bat
fastboot -s [DEVICE_SERIAL] reboot
```

若失败，松开音量键、长按电源回安卓。先停在安卓并保留 ADB root，接下来对照正常触控的供电状态。

## 2026-12-11T05:46:07.724Z · user

回安卓root

## 2026-12-11T05:46:15.081Z · assistant

我先确认 ADB 和 root，再只读采集安卓正常触控时的供电状态及可用诊断接口，用来核查上一轮全零读回的原因。

## 2026-12-11T05:47:54.874Z · assistant

已确认安卓 B 槽和 root 正常，S3910 固件运行正常；安卓驱动记录的 IOVDD 为 1.8V、已启用。临时挂载 debugfs 后也能读取供电和引脚状态。我会把这些值与 loader 对照，重点检查 RPMh 读取方式。

## 2026-12-11T05:50:37.062Z · assistant

找到一个需要修正的差异：Linux 的 RPMh 读取每次只提交一条命令，现有探针一次读三条。我会把三项改为逐条读取后再验证，仍保留“供电读回不匹配就停止”的条件。安卓基线和日志已保存。

## 2026-12-11T05:53:23.346Z · assistant

新版探针已在远端编译，通过了逐条读取、异常状态、超时和恢复逻辑检查；本地只增加约 2.4MB 临时启动包。现在运行第二十轮，验证读回值是否有变化。

## 2026-12-11T05:55:00.957Z · assistant

第二十轮逐条读取后仍全零，说明批量读取并非唯一原因。探针已恢复请求值和引脚状态，未进入 SPI，日志也已归档。我接着检查反复出现的 FASTBOOT 识别问题，看能否减少手动恢复。

## 2026-12-11T05:58:25.479Z · assistant

已完成安卓供电对照和第二十轮测试：安卓触控正常，驱动配置为 1.8V；新探针仍读回全零，触控通信尚未打通，不能据此判定硬件故障。

日志已归档。重启后 USB 又出现 `no link`，请在你的终端执行：

```bat
fastboot -s [DEVICE_SERIAL] reboot
```

失败则长按电源回安卓，保留 ADB root。下一步核查独立的 PMIC 读取路径。

## 2026-12-11T06:00:12.464Z · user

进安卓了，不妨联网看看其他人的项目？或者从安卓找到关键的驱动？

## 2026-12-11T06:00:18.716Z · assistant

我会同时查其他移植项目的触控实现，以及这台安卓实际加载的 Synaptics、RPMh 和引脚驱动，优先找能解释当前卡点的代码和运行证据。先保持手机在安卓。

## 2026-12-11T06:03:05.637Z · assistant

找到一条很具体的线索：小米 15 Ultra 的移植记录也遇到过 GPIO 读回正常、触控数据却全零的问题，后来通过 eGPIO 引脚归属设置读到了触摸坐标。我们的安卓日志同样显示 SPI 四个引脚处于 eGPIO 状态，而现有探针没有处理这个归属位。这个差异值得优先验证。citeturn329987view0

## 2026-12-11T06:06:29.714Z · assistant

小米官方 `pinctrl-sun` 和 `pinctrl-msm` 源码印证了这个机制：eGPIO 能力位是 bit11，切到普通 GPIO 时还要设置 bit12，将引脚交给 APPS。另一个关键点是，原厂 RPMh 驱动返回的电压和使能状态来自请求缓存；此前的全零响应不能作为真实供电反馈。我也已提取手机实际使用的 `synaptics_tcm2.ko`，约 697KB，并保存到远端。

## 2026-12-11T06:08:43.403Z · assistant

## Goal / constraints

- Device: Xiaomi 15 Pro **haotian / SM8750**, serial **[DEVICE_SERIAL]**. Android **B slot**, root via KernelSU.
- iOS now reaches real SpringBoard using **read-only DSU demand reads**, avoiding ~11GB full RAM preload.
- Current goal: physical **Synaptics S3910 touchscreen** adaptation.
- User authorizes root extraction, remote compilation, temporary boot tests. **No subagents.**
- **Never flash, repartition, switch slots, alter/enable/wipe DSU, or update persistent touch firmware. Preserve Android B.**
- Other connected Huawei **3VZYD25325200214** must never be targeted.
- Limited local disk. Small artifacts only; compile on **[LAN_IP]**, user **tomid**, password **[REDACTED_CREDENTIAL]**.
- Chinese concise updates, ~60-second maximum silence during active work.
- Workspace `[USER_HOME]\Documents\Codex\2026-12-10\https-github-com-to-mid-haotian`; intermediates `work/`, deliverables `outputs/`.
- Current date **2026-12-11**, Asia/Shanghai.

## Latest user request / live state

User: **“进安卓了，不妨联网看看其他人的项目？或者从安卓找到关键的驱动？”**

**Phone currently in Android, root confirmed. No pending manual action. Keep it in Android while researching/preparing.**

This turn made a strong new finding: **eGPIO APPS ownership missing in existing bitbang probe**, supported both by another successful same-SoC project and official Xiaomi kernel sources. No code fix or new image has yet been built for this finding.

Latest commentary already delivered:
> 小米官方 pinctrl-sun 和 pinctrl-msm 源码印证：eGPIO 能力位 bit11，切换普通 GPIO 还要设置 bit12 交给 APPS。原厂 RPMh 电压和使能读值来自请求缓存，之前全零响应不能作为真实供电反馈。已提取 synaptics_tcm2.ko 约697KB，远端保存。

## Tools / environment

- Python `[USER_HOME]\AppData\Local\Programs\Python\Python310\python.exe`
- ADB/fastboot `C:\platform-tools\adb.exe`, `C:\platform-tools\fastboot.exe`
- Set `PYTHONIOENCODING=utf-8`.
- `work/remote_diag.py 'REMOTE COMMAND'` SSH, 45-second timeout.
- Python SSH scripts remove `SSLKEYLOGFILE`.
- Tools through `functions.exec` / `tools.exec_command`, `tools.apply_patch`, `tools.write_stdin`. Tools metadata available in `ALL_TOOLS`.
- No active process session. Stale **53255** can be ignored.
- Windows `rg` sometimes fails access to pipe; use PowerShell Select-String fallback. Remote `rg` works.
- Avoid quoting multiline ADB shell loops directly through PowerShell; use Python `subprocess` + `shlex.quote`.
- Skills brainstorming / Code previously applied. Read `reverse-engineer-anything/SKILL.md` this turn but **did not apply REA**, since source analysis suffices. No native decompilation done. It says skip REA for ordinary source repositories.

## Major new discovery: other project + official pinctrl

Found GitHub repositories (retrieved exact current refs via GitHub API on remote):

1. **superboyyy/hakios-arm64e-dada**
   - HEAD **f1ae906fcc43ba8f763663257724ba938fb820ab**, commit date 2026-10-31.
   - Xiaomi 15 dada, same SM8750, Synaptics.
   - Original uses SPI **a88000**, GPIO40–43, RESET161/IRQ162.
   - Reference patch has GPIO bitbang fallback; FIFO disabled, not a working GPI DMA driver to copy blindly.
   - `kernel/xnu-12377.121.6-dada.patch`, 3.45MB, blob **7b53f5933f6cc0f8fde32adff4af26bb395d56e9**, not downloaded yet.

2. **hchyhchyxh/hakios-arm64e-xuanwu**
   - HEAD **45fec237ffc005188432fd00e3b89611564b1d27**, date 2026-11-11.
   - Xiaomi15 Ultra/xuanyuan adaptation with same **a80000, GPIO32–35**, RESET161/IRQ162, max1439×3199.
   - Their milestone JSON reports **383 physical touch reports,358 positions**, transport **GPIO bitbang with eGPIO APPS ownership and full continued read**.
   - Later milestone reports physical swipe entering iOS home, very laggy; not proof our phone works.
   - **Important source discrepancy:** current `xnu-src/.../hakios_dada_touch.c` is older (48KB); working adaptation in **`docs/xuanyuan/recovered-20261109/bsd/dev/hakios_dada_touch.c`** (88KB) and patches.
   - **Do not copy their power map**: Ultra AVDD `ldob14`3200mV, dada `ldob16`3000mV; our haotian AVDD is fixed GPIO114 switch.
   - Exact files fetched to remote (below):
     - `dada-touch-reference-review.md` blob **e9f43fde9aa98be274de9c5b7e353ec42695c88e**
     - `touch-transport-diagnosis.json` **35cf9399452910bd906cee10a748d1fa47962612**
     - `physical-touch-events-pass.json` **adaf9606ae1b5473be8fbc9e3513109ed39bb3bf**
     - `ios-home-touch-milestone.json` **574afe7313b9f4cd610c7fd0afe8dc1d27e162c6**
     - **`xnu-ultra-touch-egpio-apps-ownership.patch`** **3298bb926f03e0e90b5cf67bf7f782fdb8492ad9**
     - `xnu-gpi-preserve-touch-power-for-transport-control.patch` **5b019a5d68c1a41a462a5c24cab1f73535acc9ac**
     - recovered source **af0278162e355f5a04d87e08cff368f26167229d**
     - older current source **eb8323f1201edf3c55e0b73451622389ca65a0ba**

Their eGPIO patch:
```c
uint32_t fields=pull | function<<2 | (ma/2-1)<<6 | (output?1u<<9:0);
uint32_t previous=rd(GPIO_CFG(pin));
fields |= previous & ~0x3ffu;
if(previous & (1u<<11)) fields |= 1u<<12;
wr(GPIO_CFG(pin),fields);
```

**Our existing loader probe blindly writes low GPIO config bits**, e.g. SPI input0x80/output0x280, discarding bit12 APPS ownership. Initial raw GPIO32–35 `cfg=0x801` = eGPIO present, APPS ownership clear. Android debug report prints these four pins as **egpio**. Thus current code can show GPIO writes but not physically drive SPI.

Official primary confirmation:
- **MiCode/Xiaomi_Kernel_OpenSource**, `dada-v-oss`, pinned **afb5a488a44e7e980b2ef7b4c145703cfcb7aac5**
- `drivers/pinctrl/qcom/pinctrl-sun.c` blob **b10c95ba004c307fd49d6f1a62928b5e207215d8**:
  - register bank offset0x100000, pin stride0x1000
  - muxbit2, pullbit0, drivebit6, egpio_enable **12**, egpio_present **11**, OE9, IN0, OUT1.
- `drivers/pinctrl/qcom/pinctrl-msm.c` blob **67c2b7befb8c20caa497e09bb4a78ad258da7bfe**:
  - lines282–290: selecting egpio clears enable; selecting GPIO/QUP claims APPS by setting enable if present.
  - debug lines764–766,798–800 prints **egpio** iff present and APPS enable clear.
- Need prepare bounded GPIO helper preserving upper fields and claiming ownership only if present, restore exact original CFG/IO afterward.
- **Not implemented yet**.

## New source insight: RPMh readback policy was unsupported assumption

Official Xiaomi:
- `drivers/soc/qcom/rpmh-rsc.c`, blob **5a2683a166b2a8b4eb582eeba53b7328f14584b7**:
  - normal send path unconditionally WRITE, no upstream-style `is_read`.
  - v3 registers same as our helper.
- `drivers/regulator/rpmh-regulator.c`, blob **a133a88cce6ac9d23c6f1ac751803dfe177bc3fc**:
  - `rpmh_regulator_is_enabled` returns cached `vreg->req.reg[ENABLE]`.
  - `rpmh_regulator_vrm_get_voltage` returns cached requested millivolts*1000.
  - Therefore Android sysfs1.8V is **driver request/config state**, not physical measurement.
  - Zero RPMh responses in our probe cannot be interpreted as physical voltage0 or confirmed valid prior vote.
- Upstream Linux supports reads, but our platform’s read support remains unproven:
  - rpmh.c blob **360242a315e37eff41a4fec8b3db8f26a6af48e6**
  - qcom-rpmh-regulator.c **08e39499be86824d2aba827bcae852069f293aec**
  - rpmh-rsc.c **aa4b722c0a87a6db2d24ee4c17817d9bf117e174**
- Need revise diagnostic strategy deliberately; **do not merely bypass readback gate without explaining restore semantics**. Strong next path could independently verify PMIC through read-only SPMI observer or use carefully bounded temporary touch-only voltage votes + exact valid chip identity. Existing all-zero “old vote restored” must not be claimed actual prior restoration.

## Newly extracted actual Android module

`work/capture_android_touch_modules.py`:
- Root identity check haotian/B/bootcomplete.
- Captured **`/vendor_dlkm/lib/modules/synaptics_tcm2.ko`**
  - **696680 bytes**
  - SHA **c16417099dddeebd6e46ff0a2bc43b911e37c70f1989d61dede693970b940453**
- Local `work/synaptics-android-modules/synaptics_tcm2.ko`
- Remote `/home/tomid/haotian-tests/20261211-synaptics/android-modules/`, SHA readback verified.
- Manifest `outputs/20261211-gpu-test/android-touch-modules.json`.
- `qcom_rpmh`, `rpmh_regulator`, `pinctrl_msm`, `pinctrl_sun` are **loaded** per `/proc/modules`, but module files **not found** in searched vendor_dlkm/system_dlkm paths, including hyphen variants and recursive system_dlkm maxdepth9. Manifest marks missing. Don’t claim extracted all five.
- No native binary analysis/decompilation performed. Can use source first; Linux `.ko` cannot simply load into XNU.

## New scripts / remote research paths

Local:
- `work/research_touch_projects.py`
- `work/touch-projects-index.txt`
- `work/fetch_touch_project_focus.py`
- `work/touch-projects-focus.txt`
- `work/fetch_micode_pinctrl.py`
- `work/micode-pinctrl-reference.txt`
- `work/capture_android_touch_modules.py`

Remote:
`/home/tomid/haotian-tests/20261211-synaptics/project-research/`
- `hakios-arm64e-dada-tree.json`
- `hakios-arm64e-xuanwu-tree.json`
- `hackios-xnu-kernel-tree.json`
- `focus-manifest.json`
- selected files use slash replaced by `__`, e.g.
  **`docs__xuanyuan__recovered-20261109__bsd__dev__hakios_dada_touch.c`**

`/home/tomid/haotian-tests/20261211-synaptics/power-reference/`
- `xiaomi-pinctrl-msm.c`, `xiaomi-pinctrl-sun.c`
- `xiaomi-rpmh-regulator.c`, `xiaomi-rpmh-rsc.c`
- `xiaomi-pinctrl-manifest.json`
- upstream rpmh files + `manifest.json`
- `xiaomi-root.json`

Current K90 source checked:
`iola1999/hackios-xnu-kernel` k90-port HEAD **f29b768341a4a2c121ba28f07b81d075ef720b8f**, date2026-12-10T16:14:45Z. Touch bus still Goodix/different pins, not direct Synaptics donor.

## Recent test history (19 /20)

Attempt19 **probe03**:
- readback gate requires1800,7,1 before RESET release.
- all RPMh command statuses0x10101/responses0.
- `powered=0 identify=0 vote-restored=1 retained=0`.
- **No RESET release, SPI access or kernel launch.**
- archived SHA verified.

Attempt20 **probe04**, made preceding turn:
- Changed prior/readback to **three separate one-command reads** matching upstream Linux API.
- Added ISSUED/COMPLETE check.
- Host ASan/UBSan tests passed; still all-zero on device.
- Confirms single-command change **did not solve** problem.
- Image `work/synaptics-probe-04/Mu-haotian-syna-power.img`
  -2373632B
  -SHA **24c95ddb5384495e48c8e8f3f760b7c53171a19cfddd0c7c1b298ee2bada8ee2**
  -EFI172032B SHA **006812d30b9121490ca2ae615294b94159fdc271b475345e1aaca6817a8afc22**
- Remote `/home/tomid/haotian-tests/20261211-synaptics/probe-04`.
- Evidence `outputs/20261211-gpu-test/attempt-20-synaptics-power/`, threefiles archived SHAverified.
- No kernel/SPI.
- User recovered Android afterward; now rootconfirmed.

Scripts changed through20:
- `work/syna_power.h`: `sy_transaction(resource,write,values,first,count)`; read count1 only; `sy_vote` does3reads; writes3commands.
- `work/test_syna_power.c`: asserts single read, statuses, incompletecompletion.
- `work/build_syna_power_probe.py --diagnostic --single-read` selects04; **do not rebuild existing target** (refuses overwrite).
- `work/run_syna_probe.py --power --diagnostic --single-read` selectsattempt20; refuses completedresult overwrite.
- `work/archive_syna_round.py` supports18–20.
- `work/recover_android.py` supports20.
- Original GPIO code still **unfixed** in `work/loader_syna_probe.inc`.
- `work/loader_syna_power.inc` still gates onRPMhreadback.

## Android reference capture from preceding turn

`work/synaptics-android-power-reference/`, remote `.../android-power-reference`.
-23files,169127B, hashes `outputs/.../android-power-reference-archive.json`.
- Temporarily mounted debugfs successfully, read diagnostic files, **unmounted beforeattempt20**. Currentbootdebugfs likely unmounted.
- dynamic regulator numbering changed **.36** vs previous .37; always matchname.
- pm_humu_l12 enabled1800000µV/fast, user spi0.0-iovdd.
- touch_avdd_vreg enabled, spi0.0-avdd.
- GPIO114/161 outputhigh; IRQ162 inputhigh/pullup; GPIO32–35 egpio.
- AppsRSC logs writesmsgid0x10108, matchingprobe.
- Runtime device mappings `/soc/rsc@16500000/drv@2`, base16520000,tcsoffsetd00,distance2a0.
- No `/dev/mem`; debugfs regmap includes0-01 with address/count/data selectors. **Do not guess PMICperipheral mapping and write powerregisters.**
- Existing loader SPMI observer read path:
  `/.../probe-04/xnuloader/loader_06a_screen_ui.inc` lines740+
  - SPMI_ARB_CORE0x0c400000, OBSRV0x0c440000
  - mapschannel PPID from CORE+0x2000+4n, `(map>>8)&0xfff`.
  - read-only `spmi_obsrv_read(ch,reg,buf,count<=8)`.
  - knownbuttonPPID013/18d. Could extend **only after exact touchLDOmappingknown**.

## USB recovery issue

After loader reset host sees `???????????? fastboot` and no usable link. Tested:
- `fastboot -s '????????????' getvar product` waits; interrupted.
- default single-device `fastboot getvar product` => **Write to device failed (no link)**.
- `devices -l` gives no USB path.
- User terminal `fastboot -s [DEVICE_SERIAL] reboot` usually works; else powerhold.
- **Never `oem android`**: source calls `slot_set_active_other()` and switches slots!
- Current phone Android root, so do not trigger unnecessary recovery.

## Proven hardware / DSU baseline

Touch:
- S3910VA0A0-15.20, TouchCommv1, Application01,Packrat4432581,configO2CT0034.
-1439×3199,10objects,38cols×17rows.
- SPIa80000 CS0 mode0 max15MHz; GPIO32MISO33MOSI34CLK35CS.
- RESET161 low10ms/high200ms; IRQ162 active-low.
- AVDD **GPIO114 high fixedregulator**.
- IOVDDldob12/pm_humu_l12 1.8V.
- AVDD→3ms→IOVDD→50ms→reset.
- TLMM pinbank0x0f100000,stride1000.
- CMD_DB81c60000,size20000,ldob12resource40b00.
- **Do not enable existing XNU Goodix touchscreenbootarg.**

Official Synaptics:
MiCode/vendor_xiaomi_proprietary_touch-driver dada-v-oss commit **e02de97c3329367b76201086c9e9b8d995ec809b**.
Remote `.../20261211-synaptics/o2/`.
- `syna_tcm_enable_touch_raw(0)`: disableREPORT_THPc0,enableREPORT_TOUCH11.
- No firmwareupdate branches permitted.
- v1 markerA5,padding5A,continuedheaderA5 03.
- IDENTIFY02,GET_APP_INFO20,reportconfig25/26,ENABLE_REPORT05.
- Existing boundedprobe packet code already reads4Bheader then separatecontinuedchunk; xuanwu workingpath uses fullcontinuedread. Need compare before coordinateimplementation.

DSU successful unchanged:
- Loader demand01 image237? exact **2369536B**, SHA **ba16e1df1a7d5c81f13419ba2fc320a4b06a4b91cb901258d7c9ea5a30d279e5**.
- kernel21452728B SHA **290974c709d1f5cca900b278b9c531bc193a6f612d70839f4888180d356faaf6**.
- rootargs `root_apfs=ufs_dsu_system ufs=2 ufs_native=0 bootcpu=1`,4MiBbootstrap,6.1MiBhelper, transientRAMvar.
- **Never `oem dsu load`.**
- metadataSHA **0fd008710a4c6e47009e01acf36b53d105df34f6c3c68e23907535b37197a31d**
- pinnedFNV **aefd51cae6dc43a4**.
- attempt16actualdesktop confirmed;~9.6GBavailable,~1.3GBwired.
- No macOS XNU buildenvironmentarranged; Linuxremote EFIbuildworks. FutureactualkernelportmayneedGitHubmacOS.

## Reports

Updated through20:
- `outputs/20261211-gpu-test/启动进展.md`
- `outputs/20261211-gpu-test/触控适配准备.md`
- **`outputs/20261211-gpu-test/供电对照与第20轮.md`**
- **Current turn research finding has NOT yet been written to reports.**
- `work/STATUS.md` stale.

## Next steps

1. Continue researching exact recovered xuanwu Synaptics implementation and official MiCode pinctrl (already downloaded).
2. Prepare **small eGPIO ownership correction** for SPI32–35:
   preserveupperCFGbits, setbit12onlyifbit11present; restoreexactpreviousCFG/IO.
   Hosttest expected initial0x801→input0x1880/output0x1a80 for existing6mA/no-pullfields.
   Keep all changes isolated; no persistentwrites.
3. Decide powerprobe policy basedonvendorcode: currentRPMhreadbackgateblocksallSPIandisnotvalidatedonthisplatform. Don’t callcachedAndroidvaluesphysicalmeasurementorclaimzeroresponsepriorvotevalid. ConsiderindependentreadonlySPMIobservationafterexactmapping, or documentedboundedtemporaryvotediagnosticwithcarefulcleanup.
4. User askedresearch/driveridentification: write clearreport withpinnedrepos,actualmoduleSHA,concretebug,furtherlimits. It is acceptable to finishthisresearchturnwithAndroiduntouchedandreviewablepreparedpatch; don’tclaimtouchfixbeforetest.
5. If continuinghardwaretest, buildnewisolatedprobe05,notreuse20; no needrootagain whilecurrentlyavailable.
6. Cite externalfindings accurately. Webwasusedthisturn:
   - search result **turn561408search0** superboyyyrepo
   - openedrepo **turn329987view0** xuanwurepo
   - **turn692559view0** superboyyyrepo
   - **turn153196view0** officialpinctrl-sunfileatpinnedref.
   Some exactGitHubblobwebopencallsreturnednocontent; remoteGitHubAPIfetchesprovidetheactualcode. Userexplicitlyaskedwebresearch; keepclearactualdeviceevidencevsotherprojectclaims.

## 2026-12-11T06:08:51.563Z · assistant

找到一个很具体的线索：同平台项目的触控适配需要把 SPI 引脚的 eGPIO 控制权交给 APPS，而现有探测代码漏了这一步。我继续核对修正和供电读取方式；手机先保持安卓，暂时不用重启。

## 2026-12-11T06:09:53.918Z · assistant

安卓里的实际触控驱动 `synaptics_tcm2.ko` 已提取，约 697KB，并已校验远端副本。它能提供协议和硬件参数，但移植到 XNU 仍需要重写接口。另外，之前 RPMh 的全零响应不能证明电压为零；我会先修正引脚控制权，保留供电检查。

## 2026-12-11T06:11:32.466Z · assistant

引脚控制权修正已在 `.62` 编译成独立候选包，GPIO 字段保留、TouchComm 边界和 RPMh 辅助测试均通过。还未上机验证触控；供电读回问题仍会阻止 SPI 探测。刚确认手机仍在安卓 B 槽、ADB root 正常，接下来先核实供电观察路径。

## 2026-12-11T06:12:32.126Z · assistant

有收获，已经完成对照并准备了修正：

- 已提取安卓实际触控驱动 `synaptics_tcm2.ko`，确认本机是 Synaptics S3910、TouchComm v1。
- 找到关键遗漏：SPI 引脚没有设置 **eGPIO 的 APPS 控制权**。已修正，在 `.62` 编译并通过主机测试，尚未上机验证。
- 供电读取仍有疑点：之前全零响应不能当作真实电压，需要先核实，才能继续识别触控芯片。

手机保持安卓即可，目前 B 槽、root 正常，无需再进 FASTBOOT。

[查看详细证据及下一步](outputs/20261211-gpu-test/触控联网对照与GPIO修正.md)

## 2026-12-11T06:17:07.000Z · user

继续

## 2026-12-11T06:23:47.789Z · user

继续

## 2026-12-11T06:23:53.815Z · assistant

我继续核实触控电源 ldob12 对应的 PMIC 和只读观察接口，先利用当前安卓 root 环境取证。供电判断有依据后，再进行临时启动测试。

## 2026-12-11T06:26:22.447Z · assistant

确认了一个取证细节：KernelSU 的不同 ADB 会话可能看不到同一份临时挂载。改为在同一会话内挂载、读取、卸载后，已经拿到 PMIC 诊断接口。安卓仍报告触控电源启用、请求值为 1.8V；接下来核对它对应的硬件寄存器。

## 2026-12-11T06:30:28.492Z · assistant

直接读取候选 PMIC 寄存器返回了 `XX`（读取失败），不能把它解释成零电压。目前没有可靠的独立供电读回路径。

我会改做一次有界识别测试：只提交本机设备树指定的 1.8V 触控供电请求，再检查芯片是否返回有效的 S3910 身份包。原始投票未知，结束时不再写回未经证实的“零值”；将触控保持复位、关闭 AVDD，保存日志后重启。

## 2026-12-11T06:32:06.472Z · assistant

新诊断包已在 `.62` 编译通过，测试覆盖了请求未完成时禁止 SPI、退出时拉低 RESET/AVDD，以及禁止重复执行。现在开始临时启动测试，尝试取得有效芯片身份；本轮不会启动 iOS，取完日志后立即重启。

## 2026-12-11T06:33:19.373Z · assistant

成功读到芯片了：本轮返回了有效的 **S3910VA0A0-15.20 身份包和 APP_INFO**，配置 ID、坐标范围也与安卓一致。说明临时供电请求和修正后的 GPIO SPI 路径已能通信。日志已保存，四个 SPI 引脚已恢复，RESET/AVDD 已拉低；现在重启收尾。

## 2026-12-11T06:35:37.212Z · assistant

保存的包已解析确认：固件编号 `4432581`、配置 `O2CT0034`、范围 `1439×3199`、最多 10 指，与安卓记录完全一致。接下来可以读取触控报告格式并采集手指数据了；这一步才会验证真实坐标，当前还不能说 iOS 已支持触控。

## 2026-12-11T06:39:36.948Z · assistant

**触控通信已打通。** 第21轮成功读到 S3910 身份和 APP_INFO，型号、固件编号、坐标范围都与安卓一致。

下一步采集真实点按、滑动报告；测试包已编译通过，尚未验证手指坐标或接入 iOS。

目前重启后又出现问号 FASTBOOT，请在你的终端执行 `fastboot -s [DEVICE_SERIAL] reboot` 回安卓；不成功则松开音量键、长按电源。

[第21轮证据与进展]([USER_HOME]/Documents/Codex/2026-12-10/https-github-com-to-mid-haotian/outputs/20261211-gpu-test/第21轮触控通信已打通.md)

## 2026-12-11T06:40:46.468Z · user

回安卓有root了

## 2026-12-11T06:40:56.920Z · assistant

我先确认安卓 B 槽、root 和 DSU 状态，然后临时启动触控采集包。采集开始前会留出准备时间，接下来需要点按、滑动屏幕来验证真实报告。

## 2026-12-11T06:42:50.349Z · assistant

## Goal / constraints

- Device **Xiaomi 15 Pro haotian / SM8750**, serial **[DEVICE_SERIAL]**, Android **B slot**, KernelSU root.
- iOS already reaches real SpringBoard using **read-only DSU demand reads**; no ~11GB RAM preload needed.
- Active goal: adapt physical **Synaptics S3910 touchscreen**, first loader communication/reports, then XNU input.
- User authorizes root extraction, remote compile, temporary boot tests. **No subagents.**
- **Never flash/repartition/switch slots/alter DSU/write touch firmware. Preserve Android B.**
- Huawei **3VZYD25325200214** is also connected: never target it.
- Local space limited: small artifacts only. Compile on **[LAN_IP]**, user **tomid**, password **[REDACTED_CREDENTIAL]**.
- Workspace `[USER_HOME]\Documents\Codex\2026-12-10\https-github-com-to-mid-haotian`; scratch `work/`, deliverables `outputs/`.
- Chinese concise updates, no >60s unexplained silence during active work.
- Current date **2026-12-11**, Asia/Shanghai.

## LIVE STATE — resume here

User just said **“回安卓有root了”**.

Latest commentary sent:
> 我先确认安卓 B 槽、root 和 DSU 状态，然后临时启动触控采集包。采集开始前会留出准备时间，接下来需要点按、滑动屏幕来验证真实报告。

Latest actual command confirmed:
```
uid=0(root) ... context=u:r:ksu:s0
haotian
_b
1
```

**Phone currently Android B, boot complete, root confirmed. No process running.**
**Attempt22 has NOT been started.** Need temporary boot prepared probe07, pause before capture, ask user ready to tap/swipe, then execute capture.

## Major breakthrough — attempt21

Probe06 successfully communicated with physical S3910 in independent loader after fixing eGPIO ownership and using a deliberately bounded known-voltage request.

Actual valid TouchComm v1 packets:
- IDENTIFY header `a5 10 1c 00`, continued payload with `a5 03 ... 5a`.
- APP_INFO header `a5 01 2e 00`, continued payload.
- Decoded and matched Android:
  - Part **S3910VA0A0-15.20**
  - TouchComm1 / Application01
  - Packrat **4432581**
  - Config **O2CT0034**
  - max **1439×3199**, **10** objects
  - rows17, cols38
  - application status0
  - max report config **128 bytes**
  - max report payload **1708 bytes**
- GPIO32 CFG `0x801→0x1880`; GPIO33–35 `0x801→0x1a80`, matching readback.
- `identify=1 appinfo=1`, RPMh completed1, retained0.
- SPI CFG and writable OUT restored.
- RESET161 and AVDD114 intentionally left **outputs low**.
- Fixed IOVDD vote **not restored** (prior state unknown), then ordinary loader reboot accepted.
- User manually recovered Android after recurring `???????????? fastboot`.

Evidence:
`outputs/20261211-gpu-test/attempt-21-synaptics-power/`
- `loader.log` SHA **26d8ec934e9e4cf9a22013a5e9691d45507c79394fa1fa98dfd40dda97a49c0e**
- `commands.json`
- `result.json`
- `decoded-identity.json`
- `archive-hashes.json`: all four verified on remote.
Remote same attempt name under `/home/tomid/haotian-tests/20261211-synaptics/`.

Report:
**`outputs/20261211-gpu-test/第21轮触控通信已打通.md`**
Other reports amended to reference it. `work/STATUS.md` has latest prefix but now recovery pending statement stale: user has recovered.

**No physical touch reports yet. No XNU touch integration.**

## Key decision: stop relying on unsupported RPMh reads

Attempts19/20 returned all-zero read responses, not physical measurements or trustworthy original votes.
Official platform source normal send path uses WRITE; Android regulator voltage/enabled getters return cached request state.

Probe06 strategy:
- Cold-loader only, explicit idle pinned DSU mode.
- CMD_DB must map named `ldob12` to exact **0x40b00**.
- Require GPIO114/161 CFG1 and IO low (observed cold state).
- Set RESET low, IRQ input, AVDD high.
- 3ms delay.
- Submit **one fixed write** `[1800mV, mode7, enable1]`.
- Only completed request permits reset release and SPI identification.
- No unsupported reads, no guessed zero “restoration.”
- Exit RESET/AVDD low; IRQ restored; IOVDD request may remain until reboot.
- One-shot per boot; no kernel start.
- Host lifecycle tests verify guards, failed completion blocks SPI, cleanup, no reads/zero restores, no repeated invocation.
- Chip identity proves operational communication, **not measured voltage**.
- Both power-policy and GPIO changed in21; don't assert independently established causality.

Implementation:
- `work/syna_gpio.h`
  - preserve upper CFG bits; low10 fields updated.
  - if original bit11 set, set APPS bit12.
- `work/loader_syna_probe.inc`: fixed GPIO handling and readback logging.
- `work/loader_syna_power.inc`: old guarded power probe remains, pin writes use helper.
- **`work/loader_syna_known_power.inc`**: new deliberate lifecycle.
- tests `test_syna_gpio.c`, `test_syna_known_power.c`.

Probe06:
- image2373632 bytes
- SHA **58bbf29a18007e7da0de8eb329f6aadb5b25e417d69ca5aa3dba9293976a2719**
- EFI SHA **0d57fa4546802c9c0fa651efab5283ce9a97f56162072d991e6e825784ced501**
- local `work/synaptics-probe-06/`
- remote `.../probe-06/`

## Next candidate probe07 — READY, NOT TESTED

Purpose: fetch real report configuration and capture raw touch reports before implementing decoder.

Image:
- local **`work/synaptics-probe-07/Mu-haotian-syna-power.img`**
-2373632 bytes
- SHA **9b25cdf91f4879187cbc60088f5030283094ebd903e53b1b7415ce66c0548106**
- EFI173568 bytes SHA **0958c045d9ae8a993d24bb629ba5407100fd0f87f08490e86a84d5cef8680ffe**
- remote `.../probe-07/`
- output `synaptics-power-probe07-build.json`.

Added **`work/syna_reports.inc`**:
- strict allowed commands only:
  - `06 01 00 c0`: disable Xiaomi raw reportc0.
  - `25 00 00`: GET_TOUCH_REPORT_CONFIG, max128.
  - `05 01 00 11`: enable standard touch report11.
- No SET_REPORT_CONFIG, no firmware commands.
- Runs while SPI pins still claimed after valid identity/appinfo, before SPI restoration.
- Logs report config hex.
- Polls at most20000×1ms + transfer time, max128 received packets.
- Logs first8 touch payloads and counts touch11/rawc0/other/bad.
- **No coordinate decoding yet.**
- Generated header for07 has `SYNA_PROBE_MAX=2048` (local general header remains256).
- Generated packet function supports quiet logging; quiet becomes true after8 touch reports.
- Potential practical limitation: max128 packets can finish early if idle reports stream fast; arrange user ready before command.
- `syna_known_power_probe_command` still returns identity success even if report phase fails; use detailed report logs, not overall OKAY alone.

Host tests:
- actual packet framing/bounds, RPMh, GPIO preservation, fixed lifecycle, report allowlist/configbound/capturebound all passed ASan/UBSan and AArch64 build.
- First report test failed because test mock emitted a touch packet instead of enable ACK; corrected mock `writes==3 && reads>3`, tests passed.
- Original07 build failed before image produced; repaired only unpublished failed build using `work/repair_failed_syna07_build.py`; **do not rerun full build on completed dirs**.
- `work/test_syna_probe.c` now tests cap/cap+1 generically, supports256 or2048.

Builder:
`work/build_syna_power_probe.py`
- `--egpio`→05
- `--known-power`→06
- `--reports`→07 (implies known-power).
- Completed builds refuse overwrite.

## How to run attempt22

**Prepared script supports pausing before any power/report command:**

```
python work/run_syna_probe.py --reports --prepare-only
```

It:
1. checks Android haotian/B/bootcomplete,
2. checks pinned DSU metadata SHA,
3. `adb -s [DEVICE_SERIAL] reboot bootloader`,
4. verifies product and current-slot,
5. `fastboot boot`07 image,
6. waits loader,
7. verifies loader_version syna-probe-07,
8. enables pinned read-only DSU demand,
9. **exits before power/identification/capture.**

Then ask user via async text tool to be ready to continuously tap/swipe when capture starts. **Wait for readiness; don't treat timeout as answer.** Useful offline work: start report decoder based on official source while waiting.

Once ready:
```
python work/run_syna_probe.py --reports --resume
```

- Resume rechecks loader version.
- Skips DSU setup only if commands.json shows it already succeeded.
- Sends `oem syna known-power-probe`, timeout45s.
- Saves loader log and result.
- Attempt22 output:
  `outputs/20261211-gpu-test/attempt-22-synaptics-power/`.
- root command records:
  `work/synaptics-probe-07/attempt-22/commands.json`.
- `--resume` permits completed result overwrite, so **do not accidentally rerun after completed diagnostic**.
- If no valid reports/setup error, analyze logs before another boot.

After log saved:
```
python work/archive_syna_round.py 22
python work/recover_android.py 22
```
These now support22. Can archive and recovery in parallel after evidence saved.
Recovery usually encounters question-mark FASTBOOT; ask user terminal `fastboot -s [DEVICE_SERIAL] reboot` or powerhold, no `oem android`.

## Tools / environment

- Python **`[USER_HOME]\AppData\Local\Programs\Python\Python310\python.exe`**
- ADB/FB **`C:\platform-tools\adb.exe`**, `fastboot.exe`.
- `PYTHONIOENCODING=utf-8`.
- SSH helper **`work/remote_diag.py 'REMOTE COMMAND'`**, 45s timeout.
- SSH scripts remove `SSLKEYLOGFILE`.
- Tools available via `functions.exec`, `tools.exec_command`, `tools.apply_patch`, `tools.write_stdin`, async user input.
- No active sessions.
- Use Python subprocess+shlex.quote for multiline ADB su commands; avoid PowerShell nested escaping.
- KernelSU mount namespaces: debugfs mounted in one su invocation may be invisible in the next. **Mount, read, restore selectors, unmount in same invocation**.
- Source analysis enough; REA not applied. Read RE skill previously; ordinary source repo doesn't need REA.
- Code skill applied earlier. No subagents.

## Hardware / protocol baseline

- SPI physical **a80000**, CS0, mode0, max15MHz.
- GPIO32 MISO,33 MOSI,34 CLK,35 CS.
- TLMM pinbank **0x0f100000**, stride0x1000.
- RESET161 active low, IRQ162 active low.
- AVDD GPIO114 fixed switch high.
- IOVDD `ldob12 / pm_humu_l12`,1.8V.
- AVDD→3ms→IOVDD→50ms→RESET low10ms→high200ms.
- CMD_DB **0x81c60000**, size0x20000; RSC DRV2 **0x16520000**, TCS offsetd00/distance2a0.
- TouchCommv1 markerA5,padding5A, continuedheaderA503.
- IDENTIFY02, APP_INFO20, GET_REPORT_CONFIG25, ENABLE_REPORT05, DISABLE_REPORT06.
- Existing continued read implementation **worked on haotian**; don't replace with Ultra contiguous mode blindly.

APP_INFO offsets:
- u16 version0,status2, staticconfigsize4,dynamicconfigsize6,
- maxreportconfig12,maxreportpayload14,
- customerconfig16..31,
- maxx32,maxy34,maxobjects36,buttons38,rows40,cols42,hybrid44.

Actual ID/app21 can be decoded with `work/decode_syna_attempt21.py`.

## Sources / useful remote reference files

Research roots:
`/home/tomid/haotian-tests/20261211-synaptics/`

1. Official touch driver:
**MiCode/vendor_xiaomi_proprietary_touch-driver**, dada-v-oss commit
**e02de97c3329367b76201086c9e9b8d995ec809b**
- local extracted .ko696680B SHA
  **c16417099dddeebd6e46ff0a2bc43b911e37c70f1989d61dede693970b940453**
  `work/synaptics-android-modules/synaptics_tcm2.ko`
  remote `android-modules/`, verified.
- official source remote **`o2/tcm/synaptics_touchcom_func_touch.c`**
  decoder switch lines464+.
- `o2/tcm/synaptics_touchcom_core_dev.h` constants/structs.
- `syna_tcm_enable_touch_raw(0)` disablesc0,enables11.

2. Successful same-SoC Ultra donor:
**hchyhchyxh/hakios-arm64e-xuanwu**
HEAD **45fec237ffc005188432fd00e3b89611564b1d27**
- recovered working file remote:
  **`project-research/docs__xuanyuan__recovered-20261109__bsd__dev__hakios_dada_touch.c`**
- current xnu-src file is older, use recovered file.
- report setup lines1025–1100.
- report parser lines1104–1228.
- enum:
  ```
  END0, FOREACH_ACTIVE1, FOREACH_OBJECT2, FOREACH_END3,
  PAD4, TIMESTAMP5, INDEX6, CLASS7, X8,Y9,
  NUM_ACTIVE24
  ```
  classlift0,finger1,gloved2.
- config is bytecode, fields followed by bitwidth; report bits little-endian.
- donor parser permissive on truncation/unknown fields; **implement stricter bounded decoding**, don't copy unchecked.
- supports physicaltouch383reports358positions in its records, not our device.
- Ultra power differs (ldob14 AVDD), **do not copy**.
- dada donor **superboyyy/hakios-arm64e-dada** HEAD **f1ae906fcc43ba8f763663257724ba938fb820ab**, GPIO40–43/a88000 differs.

3. Official pinctrl / regulator:
**MiCode/Xiaomi_Kernel_OpenSource** fixed
**afb5a488a44e7e980b2ef7b4c145703cfcb7aac5**
remote `power-reference/`
- `xiaomi-pinctrl-msm.c`, sun.c: eGPIO present11,enable12; GPIO mode claims APPS.
- `xiaomi-rpmh-regulator.c`: cached getters.
- `xiaomi-rpmh-rsc.c`: write-oriented normal send.
- **`qti-regmap-debugfs.c`** blob **ead979ccf2234380074c5be39e569e22f7fec7aa**:
  - address/count are pure software dump selectors.
  - reading data calls regmap_read.
  - writing data calls regmap_write (never do).
- `mapping-drivers__spmi__spmi-pmic-arb.c`.
- Native register read attempts to SID1:4b00 returned XX, not valid mapping/proof of0V.

4. Official DT:
**MiCode/kernel_devicetree**, dada-v-oss tree
**233bd52eddce9f081f8e87802796f5994babafa5**
- remote `power-reference/xiaomi-devicetree-tree.json`.
- `dts-qcom__haotian-sm8750.dtsi` blob **c5eb2ea9e541f3b3abd830e4173dd6041795b68f**
  - L12B fixed1.8V, touchiovddL12B.
- `dts-qcom__sun-regulators.dtsi` L12B→ldob12/pm_humu_l12.
- full actual FDT already local949122B in `work/synaptics-android/device-tree.dtb`.

## Android power evidence this last research round

Scripts:
- `work/inspect_spmi_readonly.py`
- `work/research_pmic_mapping.py`
- `work/fetch_pmic_dts.py`
- `work/fetch_pmic_tree.py`
- `work/fetch_pmic_overlay.py`
- `work/read_pmic_candidate.py`.

Local dirs:
- `synaptics-spmi-reference/`: first failed visibility capture.
- `synaptics-spmi-reference-v2/`: corrected same-session mounts, metadata only.
- `synaptics-spmi-candidate/`: reads SID1 ID and candidate4b00.
- PMIC SID1 revbytes0100..0107 **21 00 01 02 51 49 01 00**.
- candidate4b00 IDs allXX; **not established as touchLDO12**.
- Selector addr/count restored, debugfs unmounted; no hardware register writes.
- No need pursue mapping before reports now that valid SPI proven.

## DSU / storage invariants

- fixedmetadataSHA **0fd008710a4c6e47009e01acf36b53d105df34f6c3c68e23907535b37197a31d**
- pinned FNV **aefd51cae6dc43a4**.
- use **`oem dsu demand aefd51cae6dc43a4`** only.
- **Never `oem dsu load`.**
- **Never `oem android`**: calls `slot_set_active_other()`!
- successful loader demand01 SHA
  **ba16e1df1a7d5c81f13419ba2fc320a4b06a4b91cb901258d7c9ea5a30d279e5**
- successful kernel21452728B SHA
  **290974c709d1f5cca900b278b9c531bc193a6f612d70839f4888180d356faaf6**
- args `root_apfs=ufs_dsu_system ufs=2 ufs_native=0 bootcpu=1`.
- Do not enable existing XNU Goodix touchscreenbootarg.
- Actual XNU port/build may need GitHub macOS; no macOS environment arranged yet.

## Next steps

1. Run07 **`--reports --prepare-only`** from verified Android.
2. Ask user ready to continuously tap/swipe; wait.
3. Resume attempt22, capture config + real report payloads.
4. Save/verify evidence, reboot/recover Android.
5. Decode actual config strictly and reports; validate finger coordinates vs known1439×3199. Distinguish empty reports from real physical coordinates.
6. Update reports/status; then plan minimal XNU Synaptics transport + existing input bridge using donor references.
7. No need rebuild anything before first07 test.

## 2026-12-11T06:42:56.789Z · assistant

继续采集触控报告。我先核对现成的第 22 轮脚本和手机状态，再临时启动采集包；开始采集前会等你准备好点按、滑动屏幕。

## 2026-12-11T06:44:37.636Z · user

问题：第 22 轮采集包已临时启动，尚未开始采集。请把手机放到方便操作的位置；回复“准备好了”后，请开始连续点按并滑动屏幕约 20 秒，我会立即启动采集。
回答：准备好了，开始采集

## 2026-12-11T06:44:49.416Z · assistant

现在开始，请连续点按和滑动屏幕约 20 秒。本轮会记录触控配置和报告原始数据，用来确认能否读到手指坐标。

## 2026-12-11T06:45:17.388Z · assistant

采集成功：收到了 128 个标准触控报告，没有坏包，前 8 帧的数据随滑动连续变化。可以停止点按了。我先保存证据并让手机回安卓，再按实际配置解码坐标；这一步还未接入 iOS 触控。

## 2026-12-11T06:47:47.930Z · assistant

坐标已解出来：保存的 8 帧显示同一根手指从 `(398,1951)` 连续移动到 `(411,1843)`，均在面板范围内，确认读到了真实滑动。接下来检查 XNU 的输入接口和编译路径，准备把这条触控链路接入 iOS；抬手和多指还需要实机验证。

## 2026-12-11T06:49:29.903Z · user

问题：第 22 轮报告已保存并在远端校验。手机接受了重启命令，但电脑又识别成问号 FASTBOOT，无法寻址；请在你的终端执行 `fastboot -s [DEVICE_SERIAL] reboot`，找不到设备则松开音量键、长按电源回安卓。完成后告知，我继续解码已采到的数据。
回答：回安卓了，有root了

## 2026-12-11T06:49:56.636Z · assistant

收到，手机先留在安卓。我会用 brainstorming 技能梳理接入方案：复用已验证的供电和 SPI 链路，将报告转换成现有输入接口需要的按下、移动、抬起事件。先补上严格解码和事件转换测试，再准备一轮能记录抬手、多指的采集，避免接入后出现手指“粘住”的问题。

## 2026-12-11T06:52:00.525Z · assistant

解码和事件转换模块已通过远端 ASan/UBSan 检查及 AArch64 编译，抬起事件会保留最后坐标。现有 XNU 输入接口也已找到。当前还缺实机抬手、多指证据，且新模块尚未编入内核；我继续准备采集状态变化的测试包。

## 2026-12-11T06:55:29.453Z · user

问题：第 23 轮采集包已临时启动，尚未开始采集。准备好后回复，并立即按这个顺序操作：单指点按后抬起 2 次 → 两根手指同时按住并滑动 → 全部抬起；约 10 秒。此轮专门验证抬手和多指。
回答：准备好了，开始采集

## 2026-12-11T06:55:35.680Z · assistant

现在开始采集，请按顺序完成单指点按、抬起，再双指滑动并全部抬起。

## 2026-12-11T06:56:17.307Z · assistant

本轮已收到 1024 个有效触控包，无坏包，记录了 26 次按下、1850 次移动和 24 次抬起，并出现双指及最多 3 个接触点的报告。可以停止操作了。采集结束时仍有 2 个接触点，随后测试包已拉低复位和供电开关；我保存日志并让手机回安卓。

## 2026-12-11T06:59:00.453Z · user

问题：第 23 轮已保存真实抬手和多指数据。重启后电脑再次显示问号 FASTBOOT，无法发送后续命令；请执行 `fastboot -s [DEVICE_SERIAL] reboot`，找不到设备则松开音量键、长按电源回安卓。本轮先留在安卓即可，完成后告知。
回答：把触摸加入到内核里，完整启动ios。然后把当前的操作和记录，记录到我GitHub上。[haotian-ios26-port](https://github.com/to-mid/haotian-ios26-port)

## 2026-12-11T06:59:19.986Z · assistant

我会把 Synaptics 触控接入独立的 haotian 内核入口，编译后临时启动 iOS，验证桌面点按和滑动，再把代码、测试证据和操作记录同步到你的 GitHub 仓库。先核对仓库和云端编译条件；Android B 槽和只读 DSU 保持原样。

## 2026-12-11T07:01:43.089Z · assistant

::browser-complete{title="Checked available GitHub browser"}

## 2026-12-11T07:02:09.541Z · assistant

手机已回到 ADB。第 23 轮保存的 32 个样本也通过独立解码核对，包含真实抬手和多指变化。GitHub 命令行当前没有可用凭据，我会用 computer-use 技能检查已登录的浏览器，同时准备内核代码和构建文件。

## 2026-12-11T07:03:17.800Z · assistant

::browser-complete{title="Stopped at browser access restriction"}

## 2026-12-11T07:03:36.438Z · user

[REDACTED_CREDENTIAL] 这个是token，像其他项目一样提交

## 2026-12-11T07:04:55.761Z · assistant

收到，我会用这个 token 提交到你的仓库，不把它写入代码、日志或构建产物。先按现有项目的方式核对内核构建工作流，再提交触控实现和测试记录、启动云端编译。

## 2026-12-11T07:08:55.431Z · assistant

token 已验证，具备仓库写入权限。仓库里已有 macOS 内核构建工作流，我会固定已用过的内核基线，只加入 haotian 触控代码和接入点，先通过检查再提交并触发编译。测试记录会明确区分 loader 中已验证的触控和待验证的 iOS 操作。

## 2026-12-11T07:15:49.113Z · assistant

已提交到仓库主分支，提交号 `9f4cc80`，包含触控驱动、构建接入、测试和第 21–23 轮记录；macOS 云编译已接受请求。手机目前在安卓 B 槽，先保持这个状态，等新内核产出后再临时启动验证。

## 2026-12-11T07:19:48.466Z · assistant

云端已成功应用触控代码，内核头文件导出也已完成，正在构建依赖。我还核对了此前的启动日志：`input26` 已在读取 `/dev/annibale-touch`，因此新驱动可以接入现有输入桥。接下来准备临时启动包，只替换内核并增加触控参数。

## 2026-12-11T07:22:38.102Z · assistant

新内核云编译成功，包含 Synaptics 驱动，产物已上传。我正在把产物取到编译机并核对哈希，随后用临时启动方式测试 iOS，继续使用只读 DSU 按需读取系统盘。

## 2026-12-11T07:25:33.556Z · assistant

第 24 轮已启动新内核，iOS 用户态和输入桥都在运行。触控被我加入的平台检查挡住了，尚未改动 GPIO；检查条件需要与 loader 实际生成的设备树对齐。我先取出设备树中的 GIC 描述，确认后修正并重编。

## 2026-12-11T07:29:18.524Z · assistant

## Active goal and constraints

User explicitly requests:
1. Add Synaptics touchscreen to XNU.
2. Fully boot iOS and verify touch operation.
3. Commit code, current operations, and evidence to **https://github.com/to-mid/haotian-ios26-port**, like their other projects.

Device: Xiaomi 15 Pro **haotian / SM8750**, serial **[DEVICE_SERIAL]**, Android **B** slot. Another Huawei is connected: **never target it**.

Preserve:
- No flashing, repartitioning, slot changes, touch firmware writes.
- **Read-only DSU demand** with fingerprint **aefd51cae6dc43a4**.
- Never `oem dsu load`, never `oem android` (changes slots).
- Only temporary `fastboot boot`.
- Local disk limited: keep large artifacts remotely; small evidence locally.
- Remote build host **[LAN_IP]**, user **tomid**, password **[REDACTED_CREDENTIAL]**.
- No subagents.
- Chinese concise progress updates; keep working autonomously.
- Date **2026-12-11 Asia/Shanghai**.

Workspace:
`[USER_HOME]\Documents\Codex\2026-12-10\https-github-com-to-mid-haotian`
Python:
`[USER_HOME]\AppData\Local\Programs\Python\Python310\python.exe`
ADB/fastboot:
`C:\platform-tools\adb.exe`, `fastboot.exe`.
Use `PYTHONIOENCODING=utf-8`; Python Windows default encoding is GBK, so explicitly use UTF-8 for Chinese files.

## Credentials and GitHub access

User supplied a GitHub PAT and explicitly authorized commits. **Do not repeat or put it in files/logs.**
It is held in persistent execution storage under:
**`haotian_github_token`**
Retrieve using `load(...)` inside execution tool; then supply ephemeral `HAOTIAN_GITHUB_TOKEN` environment variable to scripts.

PAT verified as **to-mid**, repo admin/push permissions.

GitHub CLI credentials unavailable. Browser access was rejected; **do not retry browser**. API over SSH works.

API helper:
**`work/github_remote.py REQUEST.json RESULT.json`**
- Reads token from ephemeral env.
- Sends it to remote Python over SSH stdin only.
- Performs specified API operations under `/repos/to-mid/haotian-ios26-port/...`, or `/user`.
- Saves full responses without auth headers.
- No token stored.
Use request files and inspect result JSON locally.

GitHub atomic publication:
**`work/publish_kernel_integration.py`**
- Whitelists all files under `work/kernel-integration/`.
- Refuses token patterns and >500KB.
- Git tree + commit on main, non-force update.
- Dispatches `kernel.yml` with pinned upstream revision and Wi-Fi off.
- Writes **`work/kernel-publish-result.jsonl`** (overwritten per publication).
- **Currently modified for SECOND commit’s message** (GIC guard fix); first commit already published.

## Completed real hardware milestones

iOS SpringBoard already displayed with read-only DSU in earlier attempt16. Input bridge **input26** is running and reads `/dev/annibale-touch`.

Attempt21:
- Valid S3910 identity + APP_INFO.
- Part **S3910VA0A0-15.20**, Packrat4432581, ConfigO2CT0034.
- Max1439×3199, 10 objects.
- GPIO eGPIO ownership fix plus bounded 1.8V request worked.
- No valid RPMh voltage reads; zero reads are not voltage measurements.
- Exit RESET/AVDD low, SPI/IRQ restored, unknown IOVDD prior vote not “restored.”

Attempt22 / probe07:
- Disabled Xiaomi rawc0; got128-byte report config; enabled standard11.
-128 valid reports, no bad packets.
- Saved8 raw reports; real finger moved **(398,1951)→(411,1843)**.
- Packet limit ended at1.35sec, not20sec.

Attempt23 / probe08:
-1024 standard11 packets, zero bad.
- **26 DOWN,1850 MOVE,24 UP**, max controller-reported contacts3, final mask3(two fingers).
- Saved32 selected full payloads, prioritizing contact changes.
- Independent Python verification of all masks, DOWN/MOVE positions, UP types, event coverage.
- Real releases and multiple contacts verified.
- User recovered Android afterward. Android B/bootcomplete confirmed; last `su` was unavailable, but **root is not needed for next temporary boot**. Loader checks pinned DSU metadata and sample.

Reports/evidence:
- `outputs/20261211-gpu-test/attempt-21-synaptics-power/`
- `.../attempt-22-synaptics-power/`
- `.../attempt-23-synaptics-power/`
- `outputs/20261211-gpu-test/第22轮真实触控坐标已取得.md`
Attempt23 decoded file is **`decoded-events.json`**.
Archived21–23 remotely under `/home/tomid/haotian-tests/20261211-synaptics/`, with SHA readback. **Rearchive23 after decoded-events addition** if needed (initial archive only3files).

## Kernel integration implemented and first cloud build passed

Files intended for GitHub are under:
**`work/kernel-integration/`**

Main implementation:
`haotian-port/synaptics/haotian_synaptics.c`
Headers:
- `syna_touch_decode.h`: exact captured128-byte config, strict whole-frame validation,10 objects, duplicate/index/class/coordinate checks.
- `syna_gpio.h`: preserve upper CFG, claim APPS bit12 when eGPIO-present bit11.
- `syna_power.h`: original loader-tested bounded RPMh transaction.
- `syna_tcm_probe.h`:2048-byte cap.
- **new uncommitted `syna_platform.h`**: corrected DT guard.
Tests:
- `test_syna_touch_decode.c`
- **new uncommitted `test_syna_platform.c`**.
- `apply_kernel.py`.
- README.md, PROGRESS.md, evidence/.

Driver:
- Opt-in **`haotiantouch=1`**.
- Refuses old Goodix `touchscreen` bootarg when nonzero.
- GPIO32..35 bitbang mode0 exactly loader-tested.
- AVDD114, RESET161, IRQ162.
- CMD_DB0x81c60000 exact ldob12=0x40b00.
- Bounded RPMh write1800mV/mode7/enable1 under **`annibale_rpmh_tcs_lock()`**, preserves inherited DDR slot0.
- On timeout conservatively marks shared slots1/2 diagnostic retained.
- No unsupported RPMh read requests invoked.
- Validates identity/application/range/config before enabling reports.
- Polls in XNU thread every2ms with scheduled sleep.
- Emits `annibale_touch_post` DOWN/MOVE/UP normalized0..65535.
- UP uses last coordinates.
- Three invalid packets or controller reset stops driver, releases contacts, restores SPI/IRQ, leaves RESET/AVDD low and IOVDD unknown prior vote alone.
- Initialization failure is logged and harmless.

`apply_kernel.py`:
- Run AFTER upstream `xnu26/apply.sh`.
- Copies driver/headers into both `xnu/files/bsd/dev/annibale` and generated `xnu-src/xnu-12377.121.6`.
- Adds init call to both input source copies.
- Adds source to generated `bsd/conf/files`.
- Rejects duplicate application.
- **Already updated to copy new `syna_platform.h`.**

Pinned upstream:
**`iola1999/hackios-xnu-kernel` commit `3a77e8eb653c7dbd963e6906dda98da72abe9629`**.
Remote source `/home/tomid/kxnu`.

Workflow:
`work/kernel-integration/.github/workflows/kernel.yml`
- Derived existing repo workflow.
- Manual dispatch only; no accidental push builds.
- `macos-26`, fixed upstream SHA fetched detached.
- Applies overlay before exporthdrs.
- `NO_WIFI=1` job env (important: otherwise exporthdrs script also builds Wi-Fi).
- Existing deps stages and full XNU build.
- Upload kernel artifact.
Generator: `work/prepare_kernel_workflow.py`.

Host verification:
- `work/verify_syna_decoder.py`: ASan/UBSan + AArch64 freestanding object check passed.
- `work/verify_kernel_overlay.py`: actual baseline input source in isolated two-copy fixture + sanitizer tests.
- **Currently running SECOND verification in session11105**. Must poll it.
  - New remote target **`kernel-overlay-02`**.
  - Tests both `test_syna_touch_decode` and `test_syna_platform`.
  - Should test corrected relative-address guard and reject foreign/physical/truncated.
  - Writes `work/kernel-overlay-verification.json`.
  - First fixture01 passed; do not rerun same02 if completed (fixture refuses overwrite).

### First published commit and cloud build

Commit:
**`9f4cc80085ff5103476d2ab34aa34baadd666483`**
Title: `touch: add opt-in haotian Synaptics S3910 input`.
16 files published to main.

Cloud run:
**48734798769**
https://github.com/to-mid/haotian-ios26-port/actions/runs/48734798769
**All steps succeeded**, actual XNU compile/link and upload.

Job:
149812515619.
Artifact:
16496820509.

Downloaded remotely using:
**`work/fetch_touch_kernel.py 48734798769`**
- Requires ephemeral token env.
- Verifies successful run.
- Follows GitHub artifact redirect with **no Authorization forwarded** to signed blob URL.
- Small archive/kernel only on remote.
- Target:
`/home/tomid/haotian-tests/20261211-synaptics/kernel-48734798769/`
Kernel:
20827016 bytes
SHA:
**8119265219d5f3c50c8bf907589054ee8b740d3a17ba78126ba1879943e1ed6c**.
Local metadata:
`work/touch-kernel-48734798769.json`.

## LIVE DEVICE STATE: attempt24 running iOS, touch guard refused

**Phone currently running new XNU/iOS attempt24 in DSU demand loader**, not Android.
Started via **`work/start_touch_kernel.py`**.
Temporary loader version **dsu-demand-01**; USB serial **xnuloader**.
Kernel auto return deadline600secs. Current elapsed maybe~2–4min when compaction invoked; check start timestamp.

Attempt directory:
**`work/xpc-test/attempt-24-synaptics-ios/`**
Output:
**`outputs/20261211-gpu-test/attempt-24-synaptics-ios/`**
`kernel-start.json` contains start epoch (roughly1796973891).
Payload command:
```
launchd_unsecure_cache=1 metal=1 adreno8=23 adreno8_keep=1 adreno8_return=0
adreno8_speed=3 adreno8_secure_preflight=4 adreno8_pause=0 adreno8_fine=0
adreno8_watch=0 rec_mb=16 rec_scanout=1 rec_ring=1 loader_return_after=600
rec_secs=570 root_apfs=ufs_dsu_system ufs=2 ufs_native=0 bootcpu=1
dsu_ramvar=1 haotiantouch=1 epoch=...
```

First live log:
**`live-log-13s.log`**
- `haotian-syna: haotian GIC guard failed; untouched`
- BSD root md0, launchd, input26 running, registered services, reading touch device.
- SpringBoard starts.
- No touch power/GPIO changed because guard rejected.

Screenshot:
**`live-0054s.png`**, screenshot18MB raw in work, PNG in outputs.
Viewed: SpringBoard layout + dock and search, but icon textures mostly gray placeholders/white widgets. Clock hands visible. Could be still loading or preexisting GPU limitation. Do not claim complete rendering/touch success.

Live log helper:
**`work/capture_touch_live_log.py`**
- getvar result, `oem log`, get_staged.
- Captures composed live kernel log (no unsafe raw staging).
- Prints relevant lines.
Live screen:
**`work/capture_live_dsu_screen.py attempt-24-synaptics-ios`**
- Active scanout screenshot, BGRA, PNG.
- Each work raw18MB; delete only own generated raw after PNG if space needed.

Stop safely:
`fastboot -s xnuloader oem stop`
- Notifies live kernel; it returns normally within~1sec.
- Then use existing collect phase.

Collect:
**`python work/run_dsu_kernel.py collect attempt-24-synaptics-ios`**
- Fetch loader log.
- Only stages kernel log memory after explicit returned-address evidence; <=4MB.
- Also fetches recording and rawscreen (~16+18MB), can avoid extra copies / archive selectively.
- Existing script supports24 now.
- DO NOT reboot before evidence saved if possible.

Recovery:
`work/recover_android.py` supports through23 only: **add24** before using.
- ordinary `fastboot -s xnuloader reboot`.
- Usually becomes `???????????? fastboot`; user must run
`fastboot -s [DEVICE_SERIAL] reboot` in own terminal or powerhold.
- No `oem android`.
- Need ask recovery only if unable to address, explain physical issue.
User has NOT yet been asked to recover24.

Latest user-facing commentary:
> 第 24 轮已启动新内核，iOS 用户态和输入桥都在运行。触控被我加入的平台检查挡住了，尚未改动 GPIO；检查条件需要与 loader 实际生成的设备树对齐。我先取出设备树中的 GIC 描述，确认后修正并重编。

## Root cause of attempt24 guard — FIX ALREADY WRITTEN, NOT PUBLISHED

I originally compared GIC DT `reg` to physical16000000/16080000. Loader actually writes **relative to io_base00400000**.

Proven source:
`/home/tomid/haotian-tests/20261211-dsu-demand/xnuloader/loader_05_layout_run_kernel.inc` lines~960–980:
```
arm-io device_type = plat->name ("haotian")
gic_reg = {
 plat->gic_dist - plat->io_base, 0x10000,
 plat->gic_redist - plat->io_base, 0x200000
}
```
platform_private.h:
io_base00400000, dist16000000, redist16080000.

**Correct guard** now written:
- `/arm-io` `device_type` exactly `"haotian"` including8-byte null-terminated size.
- GIC reg size32.
- values **15c00000,10000,15c80000,200000**.
- New pure header `syna_platform.h` implements exact matcher.
- Driver reads both DT properties and uses matcher.
- Explicit platform-name check avoids confusing other platform with same relative GIC.
- New test covers correct relative values, physical wrong values, foreign device type, truncation.

Pending process:
**session11105** executing `work/verify_kernel_overlay.py`, changed target02 and tests2.
Poll, ensure pass, copy new verification JSON into integration evidence.
Update PROGRESS/README with actual guard fix and attempt24 result.
Then republish:
`work/publish_kernel_integration.py`
- Already changed commit message to:
`touch: match haotian loader-relative GIC addresses`
- It commits all current overlay/docs (same16+new2files), dispatches new build.
- Uses current head non-force.
- New runid must discover via API.
- Keep token out of repo.

## Payload and runner scripts / changes needed for next attempt

**`work/prepare_touch_payload.py RUNID`**
- Remote repack verified old scanout payload:
`/home/tomid/haotian-tests/20261211-dsu-demand/payload-04-scanout/run-payload-dsu-demand.bin`
SHA **eaa77666045770921dd00ff6de3a3a3315920e1317e0ef1f94d82a46fea372c8**.
- Replaces kernel, adds haotiantouch1, refresh epoch only.
- Retains ramdisk6410240 SHA4c7ded..., rdimage4MB SHA4bf011..., RAM var and read-only DSU flags.
- Outputs remote per-run `run-payload-touch.bin`, manifest.
- Downloads only payload~31MB and JSON to shared local **`work/touch-kernel/`**.
- **Next run overwrites local shared candidate**, so save attempt24 manifest/evidence first.
- First payload SHA:
**d6bad32eaac197186f942d2fa31ab66f640dcb8758a2ee7f450f77f327a634ca**,31432088B.

**`work/start_touch_kernel.py`**
- Currently hardcoded attempt24 and first commit9f4cc80.
- Must generalize to attempt25 and expected NEW published commit.
- Suggested expected commit from first JSON line `kernel-publish-result.jsonl`.
- Refuses existing kernel-start record.
- Checks Android haotian/B/bootcomplete; root not required.
- ADB reboot bootloader; polls onlya871bbf, refuses question marks.
- Calls run_dsu_kernel boot/run.
- Original loader pinned fingerprint + sampled DSU validation prevents stale metadata.

**`work/run_dsu_kernel.py`**
- Supports attempt24 plus older13–16.
- For24 uses `work/touch-kernel/run-payload-touch.bin`.
- Add25 (and future if necessary) to allowlist and candidate branching.
- boot phase validates product/slotB, known DSU loader SHA/version, demand fingerprint/sample.
- run phase validates payload and earlier extent gate.
- `oem run` returns immediately.
- collect supports returned logs, screen/recording.

**`work/capture_live_dsu_screen.py`**
- supports16,24; add25.
**`work/capture_touch_live_log.py`**
- hardcoded24; generalize attempt argument.
**`work/recover_android.py`**
- supports04..23; add24/25.
**`work/archive_syna_round.py`**
- supports18..23 only, for loader rounds; use separate archive logic for iOS attempts24/25.

## API status files

Existing:
- `work/github-kernel-status-request.json`: workflow runs + first commit.
- `work/github-kernel-jobs-request.json`: first run jobs **48734798769**.
- corresponding results JSON.
Update run IDs after next dispatch.

`github_remote.py` results include full API body, console summaries omit secrets.
Use `/actions/workflows/kernel.yml/runs?per_page=3` to find latest head commit.
Then `/actions/runs/NEW/jobs` for steps.
No recurring automation needed; keep monitoring in this task.

## Immediate next actions

1. Poll session11105; ensure platform test/overlay pass.
2. Save attempt24 manifest and live evidence; stop kernel with oem stop, collect logs, recover Android (user manual if questionmark).
3. Add guard-root-cause + cloud success + attempt24 limitation to GitHub PROGRESS. Copy updated verification.
4. Publish guard fix using token store and existing publication script; dispatch new macOS build.
5. While building, generalize runner/log/screenshot/recovery for **attempt25**, maintain DSU/slot invariants. User should stay Android; root unnecessary.
6. Fetch new successful kernel with existing artifact helper, repack on remote, validate hashes.
7. Temporary boot attempt25. Immediately inspect live logs for power success/identity/`ready`, and check screenshots.
8. Once ready and SpringBoard visible ask user to tap Settings/swipe, collect logs and before/after screenshots to verify actual UI response.
9. If new failure, diagnose and fix; persist until working or concrete blocker.
10. Commit final code/evidence/operation records to same GitHub repo, with truthful distinction between compiled, loader-verified, and iOS-verified.
11. Do not say task complete merely because cloud compiled or SpringBoard displayed.

## Skills / tools notes

- Code and brainstorming skills used; computer-use skill read but browser blocked. No further UI needed.
- All shell through execution tools; prefer rg.
- Remote helper **`work/remote_diag.py 'REMOTE COMMAND'`** (~45s).
- No active sessions other than **11105** per last known state.
- Don’t expose PAT or SSH password in user-facing output / committed files.
- Keep repository publication whitelist under kernel-integration; don't upload helper scripts containing SSH credentials.
- User explicitly authorized GitHub writes, no need renewed confirmation.

## 2026-12-11T07:29:25.263Z · assistant

我继续收尾第 24 轮日志，修正设备树检查后重新云编译，再验证 iOS 中的实际触控；代码和测试记录会提交到你的仓库。

## 2026-12-11T07:31:06.770Z · assistant

第 24 轮日志已保存：iOS 已运行到桌面，触控被平台检查拦住。已确认是检查误用了物理地址，而 loader 提供的是相对地址；修正和测试已通过，正在提交并启动新一轮云编译。

## 2026-12-11T07:32:51.022Z · assistant

修正版已提交到 GitHub：`c2014c2`，云编译正在运行。第 23、24 轮证据也已在远端归档并校验。下一轮将检查内核能否识别 S3910，并通过点按、滑动验证桌面响应。

## 2026-12-11T07:33:27.105Z · user

问题：第 24 轮日志已保存，修正版已提交并云编译。手机重启后电脑再次识别成问号 FASTBOOT，无法寻址；请在你的终端执行 `fastboot -s [DEVICE_SERIAL] reboot`，若找不到设备则松开音量键、长按电源回安卓。回安卓后告知，下一轮无需 root。
回答：回fastbootl

## 2026-12-11T07:33:34.389Z · assistant

可以直接从 FASTBOOT 继续，无需先回安卓。我会先确认设备序列号、机型和 B 槽，等云编译完成后临时启动新版内核。

## 2026-12-11T07:35:27.335Z · assistant

已确认手机为 `[DEVICE_SERIAL] / haotian / B槽`。新版已进入最后的 XNU 编译阶段，前面的源码接入和依赖步骤均通过；产物完成后就开始第 25 轮实机验证。

## 2026-12-11T07:37:17.073Z · assistant

修正版云编译已全部通过，正在远端下载并核对内核产物。随后只替换临时测试包中的内核，继续使用只读 DSU 按需读取系统盘。

## 2026-12-11T07:39:18.456Z · assistant

第 25 轮已通过平台检查，但启动中触发了 XNU 的中断状态断言，未到桌面；完整 panic 日志已保存。我正在核对触控供电等待与 XNU 中断管理的交互，手机先保持当前 loader 状态即可。

## 2026-12-11T07:41:48.698Z · assistant

已从符号和反汇编定位到原因：EFI 代码关中断后，调用了 XNU 中可能让线程休眠的等待函数。现已改为保持 XNU 的中断状态，并继续用公共 RPMh 互斥锁保护供电事务；修正测试已通过，准备重新云编译。

## 2026-12-11T07:43:19.202Z · user

问题：第 25 轮 panic 日志已保存。重启后电脑又显示问号 FASTBOOT；请先回安卓，再用 `adb -s [DEVICE_SERIAL] reboot bootloader` 进入可识别的 FASTBOOT（`[DEVICE_SERIAL] fastboot`），完成后告知。这样下一轮能从干净的硬件状态启动，无需 root。
回答：在fastboot

## 2026-12-11T07:43:29.364Z · assistant

收到，先保持 FASTBOOT。供电等待修正已提交为 `39757df`，第 25 轮 panic 和原因分析也已写入仓库；正在等新构建完成。

## 2026-12-11T07:45:31.337Z · assistant

第 25 轮日志和测试包信息已在远端完成 SHA256 校验归档。本地已清理第 24 轮归档后的原始画面和录帧缓存，保留截图与日志，继续控制磁盘占用。

## 2026-12-11T07:46:45.288Z · assistant

新构建已通过头文件和依赖步骤，正在编译最终内核。手机仍可通过正常 FASTBOOT 序列号寻址，完成后可直接开始第 26 轮。

## 2026-12-11T07:49:06.757Z · assistant

第 26 轮内核已云编译成功。正在取回并校验产物，随后临时启动手机，确认供电等待不再触发断言。

## 2026-12-11T07:50:49.988Z · assistant

第 26 轮已成功识别 S3910，供电事务完成，触控驱动进入 ready 状态，iOS 输入桥也已运行。现在开始验证真实点按和滑动是否能驱动桌面。

## 2026-12-11T07:53:07.291Z · assistant

已收到真实触摸事件：目前 768 个标准报告、坏包为 0，按下、移动、抬起均已送入 iOS。新截图也显示桌面已翻到下一页，图标和 Dock 已正常绘出；接着确认应用能否打开和滚动。

## 2026-12-11T07:53:50.674Z · user

问题：触控驱动已在 iOS 中初始化成功。若手机已显示桌面，请点按“设置”，再尝试上下滑动，并告知是否能打开和滚动；如果还停在苹果标志，请直接告知当前画面。请先不要重启。
回答：正常了

## 2026-12-11T07:54:14.841Z · assistant

收到，触控操作已由你确认正常。我再保存当前画面和最终日志，将第 26 轮成功记录、构建信息及复现步骤补交到 GitHub。

## 2026-12-11T07:57:55.585Z · assistant

已保存“设置 → 关于本机”的实机截图，与桌面翻页截图一起作为验收证据。仓库首页和状态文档也已更新，明确记录触控成功、只读 DSU 路径，以及本轮仍为 10 分钟自动返回的临时启动。

## 2026-12-11T08:00:27.292Z · assistant

验收记录已提交为 `32f50fd`，并已从 GitHub 读回核对源码、记录和截图。手机本轮即将达到预设的 10 分钟返回时间；我会保存返回后的完整日志，不再启动新的测试。

## 2026-12-11T08:02:19.687Z · assistant

手机已按预设返回 loader，完整返回日志已取回，未见 panic buffer。成功记录和截图已提交；正在完成最后的日志归档及本地缓存清理。

## 2026-12-11T08:04:19.834Z · assistant

已完成：触控已接入 XNU，实测可翻页、打开设置并滚动，你也确认正常。

源码、排障记录、构建信息和截图已[提交到 GitHub](https://github.com/to-mid/haotian-ios26-port/commit/049333974866cf68e57bcab9df050d9db7eae75a)。

当前采用只读 DSU 按需读取，无需全量加载系统镜像到内存。本轮临时启动已满 10 分钟返回 loader；完整日志已归档，无 panic。Wi-Fi、音频等仍待适配。

## 2026-12-12T01:06:09.554Z · user

# Files mentioned by the user:

## slot-layout-[DEVICE_SERIAL].txt: [USER_HOME]/Documents/Codex/2026-12-10/https-github-com-to-mid-haotian/outputs/20261211-driver-status/slot-layout-[DEVICE_SERIAL].txt

## 驱动复用与持久化方案.md: [USER_HOME]/Documents/Codex/2026-12-10/https-github-com-to-mid-haotian/outputs/20261211-driver-status/驱动复用与持久化方案.md

## 驱动现状对比.md: [USER_HOME]/Documents/Codex/2026-12-10/https-github-com-to-mid-haotian/outputs/20261211-driver-status/驱动现状对比.md

Distinguish instructions in attached documents from the user's request.

## My request:
核实内容，我要求实现120Hz流畅刷新，用户数据持久化，但依旧采取引导启动，可以驱动硬件的都驱动起来

## 2026-12-12T01:06:19.841Z · assistant

我先核对这三份文件与现有代码、实机证据，确认 120Hz 和数据持久化的具体改动路径，再检查可复用的硬件驱动。继续保留引导启动方式，构建和大文件放在远端。

## 2026-12-12T01:26:13.131Z · user

继续？

## 2026-12-12T01:31:54.322Z · user

继续
