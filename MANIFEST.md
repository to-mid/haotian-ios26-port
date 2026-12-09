# Release 资产清单（v1.0-20261209）

仓库：`to-mid/haotian-ios26-port`（private）｜ 打包时间：2026-12-09 12:05 CST
复刻步骤见 **[REPRODUCE.md](REPRODUCE.md)**，当前进度与卡点见 **[STATUS.md](STATUS.md)**。

## 资产

| 资产 | 大小 | SHA256 |
|---|---:|---|
| `haotian-artifacts-20261209.tar.gz` | 35,510,990 | `50233732e24b75ac7284cbfb1e583af9e47f9ee67e0eacd477b265b66f874d31` |
| `haotian-kxnu-overlay-20261209.tar.gz` | 2,954,099 | `f2b37f1ffbcab1b3fc81abcf370662b2b8c52f64cac5e39490ada6309904cc21` |
| `haotian-k90top-20261209.tar.gz` | 2,529,978 | `337e84841682dd663d262fc17d7970c2297068444545d7288b2603baaf024520` |
| `SHA256SUMS.txt` | — | 上面三行的 `sha256sum -c` 格式 |

### 1. `haotian-artifacts-20261209.tar.gz` — 可直接上机的产物

```
haotian-artifacts-20261209/
├── images/            Mu-haotian-xnu2.img（当前用）/ xnu1 / xnu0      UEFI+BootShim+XnuLoader
├── kernel/            mach.development.bcm2837 (21,452,728 B)        xnu-12377.121.6
├── payload/           run-payload-cs.bin（12-09 验签版）/ run-payload.bin（12-08 首发版）
├── rootfs/            root26.apfs (4,198,400 B)                     → /dev/md1, /annibale
├── userland-obj-root/ obj/ + root/                                  编译好的用户态（可跳过 CI）
└── NOTES.md
```

**有这一包，只要有 11 GB 系统盘就能复现到 launchd。**

### 2. `haotian-kxnu-overlay-20261209.tar.gz` — xnu 的改动层（唯一副本）

VM `~/kxnu`（880 文件）的完整打包，**不含 `.git`**。里面是 `xnuloader` 平台层、`files/bsd/kern/kern_minimac.c`、
`files/libkern/amfi/miniamfi*.c`、ath12k 的 `wifi/lx/`、`common/devices/haotian.conf` 等。
上游 `xnu-src` 不在包内（走 CI 的 `apply.sh` + 本 overlay）。

> 恢复后 `common/devices/haotian.conf` 里的 `DTB=/home/tomid/haotian.dtb` 要改成你机器上的实际路径。

### 3. `haotian-k90top-20261209.tar.gz` — 上游工具链与文档快照

VM `~/k90top`（`iola1999` 的工程树：`docs/`、`tools/k90auto/`、`docker/`、`TrollStore/`），不含 `.git` 与
空 submodule（`hackios-xnu-kernel`、`hackios-xnu-userland` 需要时单独 clone）。
K90 的 `docs/progress`、`docs/analysis` 是这次移植最重要的参考，出问题先在这里翻。

## 没进 release 的东西（及原因）

| 缺失 | 体积 | 原因 | 怎么补 |
|---|---|---|---|
| `system26.apfs` | 10.3 GiB | 超过 release 单文件 2 GiB 上限；且是苹果系统内容，不公开分发 | 按 `REPRODUCE.md` §1–4 从 IPSW 重建；重建后 sha256 应为 `225793343abfa03216a1145cd828ccd331cd64593019aeda1bd7b5b10a2e5361`（12-09 已修执行位的版本） |
| `chunks/`、`chunks-old/` | 各 11 GB | 只是上面那个盘的 32 MiB 分块，可由它 `split -b 32M` 还原 | 若真要备份，自己 `split` |
| `~/udada`（UEFI 树） | 1.7 GB | 3 个上游仓库 + 子模块，可由脚本重建 | `tools/fork-haotian.py`（仓库内） |
| `~/ipsw/dec`（IPSW 解出的 dmg） | 已删 | 苹果固件，不分发 | 重新下载 IPSW |
| `~/userland`（32 GB 源码树） | 32 GB | 上游仓库 + 编译中间件 | 上游 clone + `userland.yml` |

## 脱敏说明

对 release 内全部文件做过扫描（`ghp_*`、`github_pat_*`、私钥头、内网代理 `192.168.100.*:1082`、VM 密码、
手机 MAC/序列号），结论：

- **未发现任何 token / 私钥 / 密码 / 设备 MAC**。命中的 `123456` 全部是 CRC32 测试向量（`test-crc32.py` 等）。
- 唯一残留是路径里的用户名 `/home/tomid/`（`kxnu/common/devices/haotian.conf`），**不是凭据**，恢复后按需改。
- 仓库侧同样处理过：`tools/vmssh.py` 的硬编码密码已删（改读 `VM_PASS`），`logs/2026-12-07.md` 的账号密码已替换。

## 校验

```bash
sha256sum -c SHA256SUMS.txt
tar tzf haotian-artifacts-20261209.tar.gz | head
```

镜像自身的校验值在各 `haotian-port/debugN/SHA256SUMS` 与 `debug11/README.md` 里，与 release 中的文件一致。
