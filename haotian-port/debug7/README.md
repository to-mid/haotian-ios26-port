# haotian UEFI debug7：本地留档与可重复构建

本目录保存 2026-12-07 debug7 的构建时资料、修正后的当前源码、完整重建结果和回滚备份。

## 结论

- 原 debug7 镜像：`Mu-haotian.img`
  - 2,301,952 字节
  - SHA256 `7b8098106c6ef512809deca0a5f2cb983edad0a8a58df01af8fdc18f47d61955`
- 修正生成脚本后完整重建：`Mu-haotian-debug7-rebuild.img`
  - 2,301,952 字节
  - SHA256 `c84a7202295d1adc70cca4b3347be11b10c0bef424791ae0f8769fdba75d9c5d`
  - 构建成功：`Return Code: 0x0`、`PROGRESS - Success`、`0052 Images Verified`
- 两个镜像的 BootShim、DTB、ramdisk、boot v4 头布局和 52 个模块 SHA1 均一致。
- 两个镜像的最终 gzip/FV 字节并不相同：重建后的 `FVMAIN_COMPACT` 占用少 8 字节，压缩后的 kernel payload 少 9 字节。模块哈希没有变化，但 GenFds 打包层的非确定性来源尚未完全定位，因此不能宣称字节级可复现。

## 已固化的修正

`tools/fork-haotian.py` 现在从 `dadaPkg` 重建时会自动恢复完整 debug7 状态：

1. `UsbConfigDxe.depex` 从 90 字节改为 72 字节，只删除无生产者的
   `EB97088E-CFDF-49C6-BE4B-D906A5B20E86`。
2. `EnableLogFsSyncInRetail` 从 `0x1` 改为 `0x0`。
3. `OcdtDxe/OplusProject.inf` 同时加入 `APRIORI.inc` 和 `DXE.inc`。
4. 恢复当前 `MemoryMapLib.c`，包括 `Log_Ring`、`Display_Reserved`、
   `DXE_Heap` / `DXE_Heap_Tail` 和 4 KiB 对齐修正。
5. 恢复 `DualSerialPortLib`、`UsbCdcAcmDxe` 和 `haotian.dec`。
6. 恢复 DSC/DXE 的双路串口接线，并修正已经过时的“只依赖
   `gEfiUsbDeviceProtocolGuid`”注释；实际 depex 是
   `gEfiUsbDeviceProtocolGuid AND gQcomUsbConfigProtocolGuid`。
7. 将 `UefiTraceDxe` 中遗留的 `DADA_IMEM_*` 标识符改为 `HAOTIAN_IMEM_*`。

`tools/patch-dsc-serial.py` 现在接受可选仓库根目录，并同时维护 DSC 与 DXE.inc。

## 安全验证

在 VM 的独立临时根目录执行生成脚本，没有先覆盖 `~/udada`。验证结果：

- 12 项生成检查全部为 `OK`。
- 生成的 `haotian.dsc`、`DXE.inc`、`APRIORI.inc`、`ConfigurationMapLib.c`、
  `MemoryMapLib.c`、`UefiTraceDxe.c`、`haotian.dec` 与当前源码逐字节一致。
- `DualSerialPortLib`、`UsbCdcAcmDxe` 目录逐文件一致。
- 生成的 72 字节 depex 与 debug7 实际文件逐字节一致。
- `Binaries/haotian` 与当前目录无差异。

随后先创建完整备份，再在 `~/udada` 实际执行生成和 DEBUG 构建。构建成功后保留重建镜像；失败时脚本会自动恢复备份。

## 目录说明

| 路径 | 内容 |
|---|---|
| `Mu-haotian.img` | 原 debug7 镜像，SHA256 `7b809810…` |
| `Mu-haotian-debug7-rebuild.img` | 修正生成脚本后的完整重建镜像，SHA256 `c84a7202…` |
| `.debug7-backup/` | debug7 修改前的四个文件 |
| `Platforms/`、`Binaries/` | 原 debug7 构建时拉取的关键源码和 depex |
| `current-source/` | 修正注释后的当前 `haotian.dsc`、`DXE.inc`、`UefiTraceDxe.c` |
| `Build/` | 原构建与重建的日志、报告、FV 内 `.dpx` |
| `archive/haotian-debug7.tar.gz` | 从 VM 拉取的原始 debug7 资料包 |
| `archive/haotian-stage-sync.tar.gz` | 同步到 VM `~/haotian-stage` 的项目源文件 |
| `archive/haotian-current-source.tar.gz` | 修正后的当前源文件包 |
| `archive/haotian-debug7-repro-backup.tar.gz` | 实际重建前的完整回滚备份 |
| `SHA256SUMS` | 关键文件校验清单 |

## VM 状态

- `~/fork-haotian.py` 已同步，SHA256 `0f35b942…`
- `~/patch-dsc-serial.py` 已同步，SHA256 `e459421a…`
- `~/haotian-stage` 已同步当前内存图、DTB、配置和项目自有驱动源码
- 旧阶段备份：`~/haotian-stage.pre-debug7-2253`
- 旧生成脚本备份：`~/fork-haotian.py.pre-debug7-20261207-2253`
- 当前 `~/udada/Mu-haotian.img` 是重建镜像 `c84a7202…`
- 原镜像仍保存在本目录和 VM `/tmp/Mu-haotian-debug7-original.img`

## 重建命令

```bash
cd ~/udada
python3 ~/fork-haotian.py ~/udada
~/uefi-venv/bin/python build_uefi.py -d haotian -r DEBUG
```

`fork-haotian.py` 会删除并重建 `Platforms/Xiaomi/haotianPkg` 和 `Binaries/haotian`，执行前应保留本目录中的回滚备份。

## 仍需注意

- debug7 同时包含 depex、LogFs 配置和 OcdtDxe 三个变量；若上机失败，严格归因仍应拆成单变量版本。
- `FVMAIN` 已使用 99%，仅剩 3040 字节。
- depex 修复只解除调度门槛；运行时 Power Control USB protocol 打开失败仍需通过日志确认。
- `tools/chk-bootimg.py` 已修正为正确的 boot v3/v4 字段布局；旧版本把 `header_version` 和 `page_size` 读错了。
