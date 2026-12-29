"""Use the stock PEACH BHI/BHIe image split (after sensor-wifi's overlay)."""
from pathlib import Path
import sys


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f"Unexpected MHI source near {old[:80]!r}")
    return text.replace(old, new, 1)


def peach_layout(text):
    """Match this phone's CNSS IPCR depth and Xiaomi MHI ring alignment."""
    if "PEACH_MHI_LAYOUT" in text:
        return text
    text = replace_once(
        text, "\t\tev_base[i] = ev_pa[i] = pa + cur;\n",
        "\t\t/* PEACH_MHI_LAYOUT: Xiaomi mhi_alloc_aligned_ring aligns by ring length. */\n"
        "\t\tif (mhi_pcie_radio_device() == 0x110e) {\n"
        "\t\t\tcur = (cur + ev_len[i] - 1) & ~(ev_len[i] - 1);\n"
        "\t\t}\n"
        "\t\tev_base[i] = ev_pa[i] = pa + cur;\n",
    )
    text = replace_once(
        text, "#define IPCR_ELEMENTS           16u\n",
        "#define IPCR_MAX_ELEMENTS       64u\n"
        "#define IPCR_ELEMENTS           ipcr_elements()\n"
        "/* Separate from alignment so the two native-MHI changes can be tested independently. */\n"
        "static uint32_t\n"
        "ipcr_elements(void)\n"
        "{\n"
        "\tuint32_t native = 0;\n"
        "\treturn mhi_pcie_radio_device() == 0x110e &&\n"
        "\t    PE_parse_boot_argn(\"pcie_ipcr64\", &native, sizeof(native)) && native == 1 ?\n"
        "\t    IPCR_MAX_ELEMENTS : 16u;\n"
        "}\n",
    )
    # The storage must have a constant bound even though the active depth is per device.
    if text.count("[IPCR_ELEMENTS]") != 5:
        raise ValueError("Unexpected IPCR backing array declarations")
    return text.replace("[IPCR_ELEMENTS]", "[IPCR_MAX_ELEMENTS]")


def native_mhi(text):
    if 'peach_ready_config(' in text:
        return text
    text = replace_once(text, '\tcontexts(ctx_pa);\n\tmhi_pcie_pause(', '''\tif (mhi_pcie_radio_device() == 0x110e) {
\t\tif (boot.bhie > BAR_MAP - BHIE_RXVECSTATUS - 4u) {
\t\t\treturn false;
\t\t}
\t\trddm_prepare(boot.bhie);
\t}
\tcontexts(ctx_pa);
\tmhi_pcie_pause(''')
    text = replace_once(text, 'if (phase == MhiDone) {\n\t\trddm_prepare',
                        'if (phase == MhiDone && mhi_pcie_radio_device() != 0x110e) {\n\t\trddm_prepare')
    text = replace_once(text, '\twhile (used > 0 && rddm.va[used - 1] == 0) {', r'''	if (mhi_pcie_radio_device() == 0x110e &&
	    ((status >> 30) != MHI_XFER_SUCCESS || (status & MHI_SEQ_MASK) != rddm.seq)) {
		printf("pcie: rddm: incomplete or stale receive status %#x, expected sequence %#x\n", status, rddm.seq);
		return;
	}
	__builtin_arm_dsb(0xf);
	while (used > 0 && rddm.va[used - 1] == 0) {''')
    text = replace_once(text, '\tif (kmem_alloc_contig(kernel_map, &copy, round_page(used),',
                        '\t/* Preserve PEACH dump offsets and final zero padding. */\n'
                        '\tif (mhi_pcie_radio_device() == 0x110e) { used = RDDM_SIZE; }\n'
                        '\tif (kmem_alloc_contig(kernel_map, &copy, round_page(used),')
    text = replace_once(text, '#define EVENT_RINGS             2u',
                        '#define EVENT_RINGS             3u\nstatic uint32_t active_rings = 2u;')
    text = replace_once(text, '{ 32 * ELEMENT, 256 * ELEMENT };', '{ 32 * ELEMENT, 256 * ELEMENT, 32 * ELEMENT };')
    for expression, count in [('EVENT_RINGS * CTX', 3), ('i < EVENT_RINGS', 2), ('EVENT_RINGS << 16', 1),
                              ('8 * EVENT_RINGS', 1)]:
        if text.count(expression) != count:
            raise ValueError(expression)
        text = text.replace(expression, expression.replace('EVENT_RINGS', 'active_rings'))
    if text.count('r < EVENT_RINGS') != 2:
        raise ValueError('unexpected control/data ring loops')
    text = text.replace('r < EVENT_RINGS', 'r < 2u')
    text = replace_once(text, 'i == 0 ? 0 : 1u << 16', 'i == 1 ? 1u << 16 : 0')
    text = replace_once(text, 'W32(at + 8, i + 1);', 'W32(at + 8, i == 2 ? 1 : i + 1);')
    anchor = '/* the host\'s half of the event rings'
    text = replace_once(text, anchor, Path(__file__).with_name('peach_ready.inc').read_text() + '\n' + anchor)
    text = replace_once(text, '\tcontexts(ctx_pa);\n\tmhi_pcie_pause(',
                        '\tactive_rings = 2;\n\tcontexts(ctx_pa);\n\tmhi_pcie_pause(')
    text = replace_once(text, '\t\t\tcontexts(ctx_pa);',
                        '\t\t\tif (!peach_ready_config()) { return false; }')
    text = replace_once(text, '\t\t\tacks += events_ack();', '\t\t\tacks += events_ack();\n\t\t\tpeach_bw_poll();')
    text = replace_once(text, '\t\tevents(0);\n\t\tms(5);', '\t\tevents(0);\n\t\tpeach_bw_poll();\n\t\tms(5);')
    return replace_once(text, '\t\tannibale_qrtr_fresh();', '\t\tpeach_bw_poll();\n\t\tannibale_qrtr_fresh();')


def firmware(text):
    text = native_mhi(peach_layout(text))
    if "PEACH_BHIE_PAYLOAD" in text:
        return text
    # Stock cnss2 sets tme_supported_image for PEACH. Its MHI host sends the
    # first sbl_size bytes through BHI and excludes those bytes from BHIe.
    # Source and exact commits: BOOT-SPLIT-20261221.md.
    text = replace_once(
        text,
        "\tentries = mhi_bhie_table(table, 4096 / sizeof(MhiBhieEntry), seg_pa, size, SEGMENT);\n",
        "\t/* PEACH_BHIE_PAYLOAD: BHI carries SBL; BHIe carries only the remainder. */\n"
        "\tuint32_t image_first = mhi_pcie_radio_device() == 0x110e ? 1u : 0u;\n"
        "\tif (image_first != 0 && size <= SEGMENT) {\n"
        "\t\tprintf(\"pcie: step 7: PEACH image has no payload after its 512 KiB SBL; refused\\n\");\n"
        "\t\treturn false;\n"
        "\t}\n"
        "\tuint32_t image_size = size - image_first * SEGMENT;\n"
        "\tentries = mhi_bhie_table(table, 4096 / sizeof(MhiBhieEntry), seg_pa + image_first, image_size, SEGMENT);\n"
        "\tif (entries == 0) {\n"
        "\t\tprintf(\"pcie: step 7: empty or invalid BHIe image table; refused\\n\");\n"
        "\t\treturn false;\n"
        "\t}\n"
        "\tprintf(\"pcie: step 7: BHIe payload offset %#x, %u bytes in %u entries\\n\",\n"
        "\t    image_first * SEGMENT, image_size, entries);\n",
    )
    return text


def scan_results(text):
    if 'PEACH_SCAN_CAPACITY' in text:
        return text
    text = replace_once(text, '#include <sys/annibale_sta.h>',
                        '#include <sys/annibale_sta.h>\n#include "../mhi/mhi_pcie_private.h"')
    text = replace_once(text, 'unsigned next;\n} result_readers[16];',
                        'unsigned next;\n\tuint16_t capacity, written;\n\tunsigned restored, named, with_ie;\n} result_readers[16];')
    text = replace_once(text, 'result_readers[r].next = 0;\n\t\t}\n\t\tindex',
                        'result_readers[r].next = 0;\n\t\t\tresult_readers[r].capacity = 0;\n'
                        '\t\t\tresult_readers[r].restored = result_readers[r].named = result_readers[r].with_ie = 0;\n\t\t}\n\t\tindex')
    text = replace_once(text, '\t\t\tresult_readers[r].data = 0;', '''\t\t\tunsigned restored = result_readers[r].restored, named = result_readers[r].named;
\t\t\tunsigned with_ie = result_readers[r].with_ie;
\t\t\tresult_readers[r].data = 0;''')
    text = replace_once(text, 'result_readers[r].next = 0;\n\t\t\tlck_mtx_unlock(&apple80211_lock);', r'''result_readers[r].next = 0;
			lck_mtx_unlock(&apple80211_lock);
			if (request->req_len == 2272 && mhi_pcie_radio_device() == 0x110e) {
				printf("apple80211: PEACH scan entries=%u named=%u with_ie=%u restored=%u\n",
				    index, named, with_ie, restored);
			}''')
    text = replace_once(text, 'const struct annibale_sta_bss *bss)\n{\n\t/* (all the room',
                        'const struct annibale_sta_bss *bss, unsigned reader, unsigned index)\n{\n\t/* (all the room')
    text = replace_once(text, 'give_network(request, bss)', 'give_network(request, bss, r, index)')
    text = replace_once(text, 'give_network(request, &state->bss)', 'give_network(request, &state->bss, 0, 0)')
    return replace_once(text, '\tbzero(result, sizeof(*result));', '''\t/* PEACH_SCAN_CAPACITY: iOS 26 reuses req_data. A previous output length
\t * is not a new capacity. Keep the original bound per scan reader. */
\tif (request->req_type == 11 && request->req_len == 2272 && mhi_pcie_radio_device() == 0x110e) {
\t\tlck_mtx_lock(&apple80211_lock);
\t\tif (result_readers[reader].data == request->req_data && result_readers[reader].next == index + 1) {
\t\t\tif (index && room == result_readers[reader].written) {
\t\t\t\tif (bss->elements_length > room && bss->elements_length <= result_readers[reader].capacity) {
\t\t\t\t\tresult_readers[reader].restored++;
\t\t\t\t}
\t\t\t\troom = result_readers[reader].capacity;
\t\t\t}
\t\t\tresult_readers[reader].named += bss->ssid_length != 0;
\t\t\tresult_readers[reader].with_ie += bss->elements_length != 0 && bss->elements_length <= room;
\t\t\tresult_readers[reader].capacity = (uint16_t)room;
\t\t\tresult_readers[reader].written = bss->elements_length <= room ? bss->elements_length : 0;
\t\t}
\t\tlck_mtx_unlock(&apple80211_lock);
\t}
\tbzero(result, sizeof(*result));''')


def join_diagnostic(text):
    if 'PEACH join stage=' in text:
        return text
    return replace_once(text, 'lx_os_tell(const char *text)\n{', r'''lx_os_tell(const char *text)
{
	/* Keep just the failure category in the kernel log when the loader log fills. */
	if (mhi_pcie_radio_device() == 0x110e &&
	    strncmp(text, "lx: THE HANDSHAKE DID NOT COME THROUGH", sizeof("lx: THE HANDSHAKE DID NOT COME THROUGH") - 1) == 0) {
		const char *stage = "unknown";
		for (const char *p = text; *p; p++) {
			if (!strncmp(p, "shown us the door", sizeof("shown us the door") - 1)) { stage = "disconnected"; break; }
			if (!strncmp(p, "a message was not good", sizeof("a message was not good") - 1)) { stage = "invalid-message"; break; }
			if (!strncmp(p, "our message 2", sizeof("our message 2") - 1)) { stage = "waiting-after-m2"; break; }
			if (!strncmp(p, "did not begin", sizeof("did not begin") - 1)) { stage = "no-first-message"; break; }
		}
		printf("apple80211: PEACH join stage=%s\n", stage);
	}''')


def apply_tree(root):
    root = Path(root)
    paths = [root / "xnu/files/bsd/dev/mhi/mhi_pcie_fw.c"]
    if (root / "xnu-src").exists():
        paths.append(root / "xnu-src/xnu-12377.121.6/bsd/dev/mhi/mhi_pcie_fw.c")
    changes = []
    for path in paths:
        source = path.read_text()
        if "mhi_pcie_radio_device" not in source:
            raise ValueError("Apply haotian-port/sensor-wifi/apply_kernel.py first")
        changes.append((path, firmware(source)))
        apple = path.parent.parent / 'annibale/annibale_apple80211.c'
        changes.append((apple, scan_results(apple.read_text())))
        lx = apple.with_name('annibale_lx.c')
        changes.append((lx, join_diagnostic(lx.read_text())))
    for path, source in changes:
        path.write_text(source)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: apply_kernel.py <kernel-tree>")
    apply_tree(sys.argv[1])
