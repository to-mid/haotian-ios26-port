#!/bin/bash
# 内存路线上机：把 system26.apfs 分块上传为常驻镜像（/dev/md0，root），再跑 kernel + root26.apfs（/dev/md1）。
#
# 前置：手机已在 loader（fastboot devices 显示 xnuloader）。不在就先：
#   fastboot boot D:/haotian-uefi/Mu-haotian-xnu2.img
#
# loader 的 ramdisk 协议（xnuloader/loader_ramdisk.inc）：
#   oem ramdisk <total_hex> <window_hex>      声明镜像总长与内存窗口，loader 分配并进入接收态
#   stage <块>                                每次下载追加到常驻区（单次上限 0xffffffff = 4 GiB）
#   全部到齐后 resident_rd_size = total       -> /dev/md0
# window 必须 32 MB 对齐（BASE_ALIGN）、<= 14 GB（MAX_MEM_SIZE_LIMIT），
# 且 total <= window - 0x38000000（RESIDENT_RD_OFFSET 128 MB + RESERVE 768 MB）。
# 64 MB 的 MAX_RESIDENT_BOOT_SIZE 只约束 platform_annibale；haotian 走 platform_haotian，不受限。
set -e

FB=${FB:-"/c/Users/28130/Downloads/Xiaomi-QC解锁BL工具v2.5Plus/tools/fastboot.exe"}
OUT=${OUT:-D:/haotian-uefi}
IMG="$OUT/system26.apfs"
PAYLOAD="$OUT/run-payload.bin"
CHUNK=${CHUNK:-33554432}               # 32 MiB per stage

[ -f "$IMG" ] || { echo "缺 $IMG" >&2; exit 1; }
[ -f "$PAYLOAD" ] || { echo "缺 $PAYLOAD（先跑 tools/mkpayload.py）" >&2; exit 1; }
"$FB" devices | grep -q xnuloader || {
  echo "loader 不在 USB 上。先 fastboot boot Mu-haotian-xnu2.img，等 xnuloader 出现。" >&2
  exit 1
}

TOTAL=$(stat -c %s "$IMG")
NEED=$((TOTAL + 0x38000000))
WINDOW=$(( (NEED + 0x1FFFFFF) / 0x2000000 * 0x2000000 ))
printf 'total  = %d (0x%x)\nwindow = %d (0x%x)\n' "$TOTAL" "$TOTAL" "$WINDOW" "$WINDOW"
# 必须带 "begin"：loader_ramdisk.inc:159 的 streaming 协议（每块累计、到齐才发布 md0）。
# 不带 begin 会落到 loader_06_usb_entry.inc:708 的旧一次性分支 —— 只有下一次下载算常驻镜像，
# 后续块全被当成 payload 覆盖，md0 最终只有第一块的大小。
"$FB" oem ramdisk begin "$(printf %x "$TOTAL")" "$(printf %x "$WINDOW")"

# 分块落在镜像同一块盘（D 盘）并**保留**，便于中断后续传。
# 注意：CHUNK 不能太大 —— fastboot.exe 用 malloc 把整块读进内存，主机内存紧张时
# 超过 ~64 MiB 就会报 "cannot load '<file>'"（实测 32 MiB 稳过，64 MiB 起失败）。
TMP=${TMPDIR_CHUNKS:-"$OUT/chunks"}
mkdir -p "$TMP"
NCHUNK=$(( (TOTAL + CHUNK - 1) / CHUNK ))
MB=$((CHUNK / 1048576))
i=0
while [ "$i" -lt "$NCHUNK" ]; do
	f="$TMP/chunk-$(printf %04d "$i")"
	if [ ! -f "$f" ] || [ "$(stat -c %s "$f")" -ne "$CHUNK" ]; then
		# 末块自然截断到文件尾；已存在且大小正确的块直接复用
		dd if="$IMG" of="$f" bs=1M skip=$((i * MB)) count=$MB status=none
	fi
	i=$((i + 1))
	SZ=$(stat -c %s "$f")
	printf '[%d/%d] %s bytes  ' "$i" "$NCHUNK" "$SZ"
	ok=0
	for attempt in 1 2 3; do
		if "$FB" stage "$f" 2>&1 | tee /dev/stderr | grep -q OKAY; then
			ok=1
			break
		fi
		echo "  (重试 $attempt)"
		sleep 3
	done
	[ "$ok" = 1 ] || { echo "块 $i 上传失败（已保留在 $TMP，可重跑本脚本续传）。" >&2; exit 1; }
	# 每 20 块查一次 loader 自己的累计，确认 streaming 真的在累加
	if [ $((i % 20)) -eq 0 ] || [ "$i" -eq "$NCHUNK" ]; then
		echo "  ramdisk-state: $("$FB" getvar ramdisk-state 2>&1 | grep -v '^Finished' | head -1)"
	fi
done

"$FB" stage "$PAYLOAD"
"$FB" oem run
# 内核运行期间 USB 被内核接管，loader 不应答；轮询设备回来再取结果
echo "--- 等内核返回（loader_return_after / iOS 关机都会让它回来）---"
for i in $(seq 1 120); do
	sleep 5
	"$FB" devices 2>/dev/null | grep -q xnuloader && { echo "  loader 回来了 ($((i * 5))s)"; break; }
done
"$FB" getvar result 2>&1 | head -1

"$FB" oem log >/dev/null 2>&1 || true
"$FB" get_staged "$OUT/ramdisk-run.log" || true
[ -f "$OUT/ramdisk-run.log" ] && {
	echo "--- $OUT/ramdisk-run.log (末 40 行) ---"
	tail -n 40 "$OUT/ramdisk-run.log"
	# loader 的 log_buf 只有 32 KB，内核日志环更大时尾部会被截掉。
	# "kernel returned: log at <pa>, <len> bytes" 给出环的物理地址与长度，用 oem stage 整段取回。
	read -r KPA KLEN < <(sed -n 's/.*kernel returned: log at \([0-9a-f]*\), \([0-9]*\) bytes.*/\1 \2/p' "$OUT/ramdisk-run.log" | head -1)
	if [ -n "${KPA:-}" ] && [ -n "${KLEN:-}" ] && [ "$KLEN" -gt 0 ]; then
		echo "--- 完整内核日志：oem stage $KPA $(printf %x "$KLEN") ---"
		if "$FB" oem stage "$KPA" "$(printf %x "$KLEN")" 2>&1 | grep -q OKAY; then
			"$FB" get_staged "$OUT/klog-full.bin" || true
			echo "--- $OUT/klog-full.bin (末 60 行) ---"
			tail -n 60 "$OUT/klog-full.bin"
		fi
	else
		echo "(日志里没有 kernel returned 行，跳过完整日志抓取)"
	fi
}
