# 截至 2026-12-12 的实际验证状态

最近一轮 MAFR 候选云构建 48959713375 成功，提交 4deed35392d664182c85142990008b8e78d5beab；内核 SHA256 c72536caa2598e8e449af653e32a44899eeb18ae0a446cdf97aef6290ced5383。

临时启动进入 iOS 桌面，47 份连续快照覆盖启动后约 25—128.7 秒。MAFR 退出指令成功发送，TE 约 120.43Hz，但 A4/AC 实际传输仍约 60.55Hz，每两个 TE 一次传输，120Hz 功能尚未修复。未测光学刷新率。

用户反馈音量键不正常、电源键正常，随后再次自动重启进入 Android。主机 run 后未下达 stop/reboot，最终 panic 未捕获，重启根因未知，不能认定 USB 松动或 sleepd 错误导致重启。日志固定长度符合 256KiB 固定头加 1MiB 环形尾的设计；刷屏会快速淘汰证据，并非已证明的日志越界。

按键日志至少出现一次音量加释放到 backboardd，以及电源按下的完整投递链路；未证明音量键完整按下/释放或音量功能通过。旧 K90 TFA 音频路径已拦截；独立 CS35 DSP 内存加载器离线测试通过，但尚无硬件 backend、未集成 XNU、未使能功放，音频未修复。Wi-Fi 和用户数据持久化未完成验收，电池采样存在，不能据此宣称整项完成。

最新只读显示传输诊断候选与音频日志审查已完成离线验证，尚未云提交或上机。手机保持 Android；每次重启会使临时越狱失效，后续特权操作需等待用户重新确认越狱。

主要证据位于 evidence-current.zip：display-mafr-candidate/RESULT-20261212.md、DEVICE-TEST-RESULT-20261212.json、device-01/、display120/mafr-01-analysis/、display120/transfer-probe/README.md、audio/LOG-RING-SLEEPD-REVIEW-20261212.md。压缩包仅包含其中的文本记录，候选源码和二进制不在归档范围内。
