# haotian 实机与构建日志 · 2026-12-13

归档按新加坡时间（UTC+8）取 12 月 13 日。包含 176 份经筛选和脱敏的显示、测试过程及驱动日志。可用 `tar -xJf engineering-logs.tar.xz` 解包。每份日志的原始相对路径、文件修改时间和归档内容的 SHA-256 见 `manifest.json`，归档文件校验值见 `SHA256SUMS.txt`。

## 实机结果

| 测试 | 观察结果 | 归档路径 |
| --- | --- | --- |
| 面板切档 / MAFR 反复启动 | 关闭切档、开启切档、开启切档并发送 MAFR 退出指令分别运行 186.5、186.6、186.2 秒，三轮均由主机主动结束 | `display-ab/` |
| TE 与 DSI 传输采样 | 切档后 TE 约 120.4 Hz，28 个 TE 边沿中有 14 个附近观察到 DSI 忙。A4 和 AC 帧计数约 59.56 帧/秒 | `display-rearm/fb-rearm/0010.42.log` |
| Android 原厂 120 Hz | 滚动时进入 1440×3200 120cmd，实测 115.0–119.5 帧/秒。byte clock 160.75 MHz，pixel clock 171.47 MHz | `android-display-root/scrolling-mode-clocks.txt` |
| iOS 继承时钟 | 面板切档前后寄存器值一致。按寄存器推算，byte clock 160.75 MHz，pixel clock 214.33 MHz，切档后约 60.50 帧/秒 | `display-clock-trace/fb-clocks/0010.40.log` |
| iOS 原厂等效分频实验 | PHY pixel 分频和 DISPCC 2/3 分频读回成功。pixel clock 推算为 171.47 MHz，byte clock 维持约 160.75 MHz，传输仍约 60.50 帧/秒 | `display-stock-pixel/fb-stock-pixel/0010.39.log` |
| 电量 / 音量 | 单独启用只读采样时 BQ27Z561 报告 97%，电压和电流有更新。至少一次音量加按下投递到 backboardd，实际音量仍不可控 | `battery-only-runtime-15.log`、`runtime-02.log` |

最后一次分频实验运行 36.1 秒后主动结束，已收到内核返回日志。主机随后发出重启命令，采样窗口内未观察到 Android ADB 回连，USB 仍枚举为 xnuloader。120 Hz 的下一项验证是对照 DPU 自动刷新和 TE 触发时序。

## 构建记录

- 合并驱动测试内核 `2accd1f`。[48993711440](https://github.com/to-mid/haotian-ios26-port/actions/runs/48993711440)
- 只读时钟诊断内核 `149fdbc`。[49092554033](https://github.com/to-mid/haotian-ios26-port/actions/runs/49092554033)
- 原厂 pixel 分频实验内核 `5a8b19f`。[49120348785](https://github.com/to-mid/haotian-ios26-port/actions/runs/49120348785)

日志保留与测试结论有关的诊断行、寄存器读数、Fastboot 阶段及结构化结果。设备序列号、DSU 指纹和网络标识已替换为占位符。
