# 两个会话的日志归档（2026-12-12）

本次归档保留两个会话的完整可见记录及两工作目录 outputs 中的文本工程证据。前一会话从 12 月 10 日延续至 12 日，当前会话为 12 月 12 日；因此同时保留 12 月 10 日的前置记录，避免截断过程。具体 UTC 起止时间、条数与文件清单见 archive-report.json 和 evidence-manifest.json。归档截止时间为 archive-report.json 的 created_utc，之后的上传操作不在本快照内。内核及 loader 文本缓冲区中的 NUL 字节以字面量 \x00 保留，每文件数量见清单，未丢弃含 NUL 的日志。

- chat-previous.md：查看 iOS 26 移植进展（同一会话的两段 rollout 已合并）。
- chat-current.md：你好。
- evidence-previous.zip / evidence-current.zip：按原目录结构保留的脱敏构建记录、上机日志、分析与校验结果；完整日志压缩保存，未截断。
- latest-status.md：最后一轮实验的实际结果及未完成项。
- evidence-manifest.json：每项原始及脱敏文本的 SHA256、大小，供追溯。
- archive-report.json / verification.json / SHA256SUMS：范围、脱敏计数、检查和文件校验信息。

已排除原始会话 JSONL、内部推理、系统和开发者提示、会话工具调用记录，以及内核/载荷/固件二进制、截图、源码脚本和缓存。仅保留用户消息与助手可见回复；问题表单回执保留问题与回答。文本工程日志中的主机命令记录属于上机证据，已脱敏。凭据、授权头、私钥、个人路径、设备序列号、局域网 IP、MAC 与邮箱均经过过滤。历史文档反映当时判断，当前状态以 latest-status.md 和后续实验结果为准。

这次提交仅为日志归档，不代表 120Hz、音量、音频、Wi-Fi 或用户数据持久化已经修复。未在此次归档任务中操作或重启手机。
