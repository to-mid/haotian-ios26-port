# haotian O2：PEACH 啟動與故障回收

## 使用者確認：「設定 → Wi-Fi」可進入但列表空白

`wifid` 可讀取結果，不代表「設定」已顯示熱點。觀察到 2272 bytes 的 iOS 26 請求。上游 `annibale_apple80211.c` 的 `result_readers` 按同一地址反覆讀取，`give_network` 卻把上次回傳的資訊元素長度當作本次容量。主機以 24、140、60 bytes 的資料重用同一緩衝區，舊邏輯回傳 24、0、0；PEACH 候選修正保存初始上限，主機回傳 24、140、60。尚未證明實機呼叫端有沿用長度。下輪查 `PEACH scan` 的 `named`、`with_ie`、`restored`，並核對設定頁。握手另記失敗階段，不改認證流程。

## 同版 120 秒連線測試

同一份載荷再次啟動，573 ms 進入 mission，20/21 啟動，676 ms 註冊無線裝置，未見 SYS_ERR。9 次掃描首輪碼 60，後 8 輪完成碼 0，wifid 共讀取 330 筆結果（含重複）。無法由此判斷「設定」的顯示情況。

118.619 s 收到一次 ASSOCIATE，129.696 s 回傳 80（EAUTH），使用者確認無法加入。`wifi/lx/src/lx_join.c` 的 `station_join` 在握手未完成時回傳該錯誤；沒有足夠記錄判斷哪一步失敗，不能據此判定密碼錯誤。未取得 DHCP 或網頁連通證據。下一步需保留不含識別碼、封包內容或金鑰的握手階段與結束原因。

## 實機更新：Actions 52439145367，d40cf007，60 秒

IPCR64 加 `pcie_rddm=1`，未開 ER2 或通知。BHI 前已提交 15 段，569 ms 進入 mission，20/21 均啟動，未見 SYS_ERR。ath12k 在驅動啟動後 655 ms 註冊，en0 站點介面建立成功。wifid 三次掃描完成碼依序為 60、0、0，分別讀到 0、15、30 筆結果（非去重熱點數）。未驗證關聯、DHCP 或網路傳輸。內核已返回，無故障轉儲。尚無同版關閉 RDDM 的實機對照，不能判定唯一原因。

Actions 52433386381 的 IPCR 16、64 兩次實機測試分別在 570、574 ms 進入 mission。隨後兩者都在通道 20 未完成時出現 SYS_ERR (0xff05)、EE 3 及 RDDM cookie。尚未到 WLAN QMI，未驗證掃描、連線或傳輸。背光上限 5460 及 K90 DMIC 停用已見於核心日誌。

本機 Android MHI 記錄的順序為 RX 向量表 (0xf0 bytes)、BHI、READY 階段頻寬及主機通知設定、BHIe、mission、通道 20/21。設備樹 `qcom,wlan-ramdump-dynamic` 為 0x780000，即 15 個 512 KiB 區段。對照 MiCode Xiaomi_Kernel_OpenSource `afb5a488a44e7e980b2ef7b4c145703cfcb7aac5` 的 `drivers/bus/mhi/host/{boot,misc,init}.c`、`misc.h` 和 vendor_qcom_opensource_wlan `0e5909a09a43e4d86f82d7ef9dbde2541b4b61c4` 的 cnss2 `pci.c:468`。

主機測試：PEACH `pcie_rddm=1` 在 BHI 前預備 RX；僅接受完成且序號相符的非空資料，保留尾端零值。另設獨立開關 `pcie_er2=1`（32 元素，IRQ 1，DB 126；不支援變速時回 NACK）及 `pcie_notify=1`（DB 124）。兩者預設關閉。未改電源、腳位或 PCIe 速率。下一次沿用 IPCR 64，只開 RDDM；故障檔僅留本機。
