# haotian Synaptics S3910

本目录接入 Xiaomi 15 Pro（haotian）的物理触控，内核基线固定为 `iola1999/hackios-xnu-kernel` 的 `3a77e8eb653c7dbd963e6906dda98da72abe9629`。在 `xnu26/apply.sh` 之后运行 `python3 haotian-port/synaptics/apply_kernel.py <kernel checkout>`，再执行通常的 exporthdrs、deps stage2 和内核构建。

启动参数增加 `haotiantouch=1`，不得启用 `touchscreen`（旧 Goodix 驱动）。驱动另有 GIC 地址及冷启动 GPIO 状态检查，未匹配时不会开启触控供电。

SPI 使用已实机验证的 GPIO32–35，保留 TLMM eGPIO 高位并取得 APPS ownership；RESET161、IRQ162、AVDD114，IOVDD 为 CMD_DB 精确映射的 ldob12/0x40b00。固定请求 1800mV、mode7、enable1，沿用有界 RPMh 事务，在内核公共 RPMh 锁下串行；不重用 DDR 槽0，不进行不受支持的电压读取。失败时 RESET/AVDD 低、SPI/IRQ 恢复，未知的原 IOVDD 请求不做伪恢复。事务未确认完成时，保守保留共享调度器的槽1和2，直到重启。

仅允许 IDENTIFY、APP_INFO、GET_REPORT_CONFIG、关闭 c0、开启 11 这五种命令。报告配置必须逐字节匹配第22/23轮捕获配置，整帧长度、对象索引、分类和坐标边界先验证，才输出事件。按下、移动、抬起通过现有 `annibale_touch_post` 到 `/dev/annibale-touch`，坐标为0..65535，抬起使用该手指最后位置。连续三个无效包或控制器重新 IDENTIFY 时停止并释放接触点。

第23轮 loader 实测收到1024个标准报告、零坏包，26次按下、1850次移动、24次抬起，最多报告3个接触点；保存32个样本作独立核验。采集结束时仍有2个接触点，因此次数差为2。此处的接触点数量是控制器观测，不等于有意放了3根手指。

目前 loader 传输与事件解码已实机验证；首版内核已通过完整云编译，第24轮运行至 SpringBoard；已修正拒绝有效设备的 GIC 相对地址检查，修正版仍须云编译和 iOS 桌面触控真机验收，不能把 loader 成功写成 iOS 触控成功。验收采用临时 fastboot boot、只读 DSU demand、RAM var，禁止刷写、改槽、全量加载DSU和写触控固件。用户目标为触控可操作的 SpringBoard；音频、基带、相机等未在此任务中宣称可用。
