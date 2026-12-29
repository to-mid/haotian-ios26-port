# haotian O2：PEACH 啟動與故障回收

Actions 52433386381 的 IPCR 16、64 兩次實機測試分別在 570、574 ms 進入 mission。隨後兩者都在通道 20 未完成時出現 SYS_ERR (0xff05)、EE 3 及 RDDM cookie。尚未到 WLAN QMI，未驗證掃描、連線或傳輸。背光上限 5460 及 K90 DMIC 停用已見於核心日誌。

本機 Android MHI 記錄的順序為 RX 向量表 (0xf0 bytes)、BHI、READY 階段頻寬及主機通知設定、BHIe、mission、通道 20/21。設備樹 `qcom,wlan-ramdump-dynamic` 為 0x780000，即 15 個 512 KiB 區段。對照 MiCode Xiaomi_Kernel_OpenSource `afb5a488a44e7e980b2ef7b4c145703cfcb7aac5` 的 `drivers/bus/mhi/host/{boot,misc,init}.c`、`misc.h` 和 vendor_qcom_opensource_wlan `0e5909a09a43e4d86f82d7ef9dbde2541b4b61c4` 的 cnss2 `pci.c:468`。

主機測試：PEACH `pcie_rddm=1` 在 BHI 前預備 RX；僅接受完成且序號相符的非空資料，保留尾端零值。另設獨立開關 `pcie_er2=1`（32 元素，IRQ 1，DB 126；不支援變速時回 NACK）及 `pcie_notify=1`（DB 124）。兩者預設關閉。未改電源、腳位或 PCIe 速率。下一次沿用 IPCR 64，只開 RDDM；故障檔僅留本機。
