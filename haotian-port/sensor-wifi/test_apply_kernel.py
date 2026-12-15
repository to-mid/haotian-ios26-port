"""Host-side static checks for the haotian sensor-wifi kernel overlay.

Run from the repository root: python3 haotian-port/sensor-wifi/test_apply_kernel.py
No kernel tree or device is needed; the checks exercise every source transform and its
idempotence against the exact upstream anchors.
"""
import importlib.util
from pathlib import Path
import tempfile
import unittest


HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("sensor_wifi_apply", HERE / "apply_kernel.py")
apply_kernel = importlib.util.module_from_spec(spec)
spec.loader.exec_module(apply_kernel)


MHI_PCIE = """\
/* the endpoint the device tree expects (wlan_kiwi, line 1005: supported-ids <0x1107>) */
#define WCN_VENDOR                0x17cb
#define WCN7850_DEVICE            0x1107

#if 0
\tprintf("pcie: the endpoint answers %#06x:%#06x, class %#08x revision %#x; the device tree expects %#06x:%#06x\\n",
\t    ep_vendor, ep_device, ep_conf(0x08) >> 8, ep_conf(0x08) & 0xff, WCN_VENDOR, WCN7850_DEVICE);
\t\t\tprintf("pcie: vendor %04x is Qualcomm; device %#x is %s\\n", ep_vendor, ep_device,
\t\t\t    ep_device == WCN7850_DEVICE ? "exactly the WCN7850 of the device tree" :
\t\t\t    "some other Qualcomm function of this card family");
\t\tif (power && ep_alive && (ep_bar0 & ~0xfu) == 0 && (ep_bar0 & 0x7) == 4) {
\t    ep_vendor != WCN_VENDOR || ep_device != WCN7850_DEVICE) {
\t    ep_vendor != WCN_VENDOR || ep_device != WCN7850_DEVICE ||
\tif (steps >= 7 && power && ep_alive && ep_device == WCN7850_DEVICE) {
#endif

bool
mhi_pcie_radio_registers(uint64_t *pa, uint64_t *size)
{
\t*pa = radio_card.bar0;
\t*size = BAR0_SIZE;
\treturn mhi_pcie_radio();
}

const uint8_t *
mhi_pcie_radio_file(const char *name, uint64_t *size)
{
\tstatic char board[32] = "bdwlan.elf";
\tconst char *last = strrchr(name, '/'), *file = NULL;
\tuint32_t firmware = 0;
\tint disk = 0;

\tlast = last == NULL ? name : last + 1;
\tif (strcmp(last, "board.bin") == 0) {
\t\t(void)PE_parse_boot_argn("pcie_bdf", board, sizeof(board));
\t\tfile = board;
\t} else if (strcmp(last, "regdb.bin") == 0) {
\t\tfile = "regdb.bin";
\t} else if (strcmp(last, "m3.bin") == 0) {
\t\t(void)PE_parse_boot_argn("pcie_fw", &firmware, sizeof(firmware));
\t\tfile = firmware == 3 ? "lfw-m3.bin" : "phy_ucode20.elf";
\t}
\tprintf("pcie: the driver asks for %s: %s\\n", last, file == NULL ? "not there" : file);
\treturn file == NULL ? NULL : annibale_image_file("fw", file, size, &disk);
}
"""

SSC = """\
\nssc_handle_std_sensor_event(void *a, void *b)
{
\twhile (r.pos < r.len) {
\t\tif (!pb_get_varint(&r, &plen) || plen > r.len - r.pos) break;
\t\tif (!copy_axes()) break;
\t}
\tif (n == 0) {
\t\treturn;
\t}
}
"""

MHI_FW = """\
\timage = annibale_image_file("fw", names[which], &disk_size, &disk);
\tprintf("pcie: step 7: SoC version %#llx (major %llu minor %llu): %s, %llu bytes from md%d\\n", soc_version,
\t    (soc_version >> 8) & 0xf, (soc_version >> 4) & 0xf, names[which], disk_size, disk);
"""

MHI_WLFW = """\
\timage = annibale_image_file("fw", "phy_ucode20.elf", &size, &disk);
\tcopy = image != NULL && size != 0 ? mhi_pcie_dma_alloc(size, &m3.addr) : NULL;
\tif (copy == NULL) {
\t\tprintf("pcie: step 9: no fw/phy_ucode20.elf, or no memory for it (%llu bytes)\\n", size);
\t\treturn false;
\t}
\tmemcpy(copy, image, (size_t)size);
\tm3.size = (uint32_t)size;
\tprintf("pcie: step 9: M3 image fw/phy_ucode20.elf, %llu bytes at %#llx\\n", size, m3.addr);
"""

ANNIBALE_LX = """\
int
lx_os_radio_registers(unsigned long long *physical, unsigned long *size)
{
\tuint64_t pa, length;

\tif (!mhi_pcie_radio_registers(&pa, &length)) {
\t\treturn ENXIO;
\t}
\t*physical = pa;
\t*size = (unsigned long)length;
\treturn 0;
}
"""

LX_HEADER = """\
/* where a radio on PCIe has its registers (BAR0): 0, or an errno (ENXIO: there is none) */
int\t lx_os_radio_registers(unsigned long long *physical, unsigned long *size);
"""

MHI_PRIVATE = "bool mhi_pcie_radio_registers(uint64_t *pa, uint64_t *size);    /* BAR0 */\n"

LX_PCI = """\
#define WCN7850_VENDOR\t\t0x17cb
#define WCN7850_DEVICE\t\t0x1107

static int probe(void)
{
\tunsigned long long physical;
\tunsigned long size;
\tstruct ath12k_base *ab;
\tu32 version;
\tint ret;

\tif ((ret = lx_os_radio_registers(&physical, &size)) != 0) {
\t\tlx_tell("lx: the kernel has no card on PCIe for the driver (%d): pcie=10 brings it up\\n", ret);
\t\treturn (ret);
\t}
\tab->id.vendor = WCN7850_VENDOR;
\tab->id.device = WCN7850_DEVICE;
\tprintf("lx: BAR0 at %#llx (%lu KiB); the chip's hardware version %#x\\n", physical, size >> 10, version);
\tab->hw_rev = ATH12K_HW_WCN7850_HW20;
}
"""


class DeviceMatrixTest(unittest.TestCase):
    def test_supported_ids(self):
        self.assertTrue(apply_kernel.is_supported_wcn_device(0x1107))
        self.assertTrue(apply_kernel.is_supported_wcn_device(0x110e))
        for other in (0x0000, 0x1106, 0x1109, 0x1112, 0xffff):
            self.assertFalse(apply_kernel.is_supported_wcn_device(other))


class TransformTest(unittest.TestCase):
    def test_mhi_pcie_family_and_firmware_fallbacks(self):
        out = apply_kernel.mhi_pcie(MHI_PCIE)
        self.assertIn("#define PEACH_DEVICE              0x110e", out)
        self.assertIn("wcn7850_family_device", out)
        self.assertIn("wcn7850_family_device(ep_device) &&", out)
        self.assertNotIn("ep_device == WCN7850_DEVICE", out)
        self.assertNotIn("ep_device != WCN7850_DEVICE", out)
        self.assertIn("mhi_pcie_radio_device", out)
        self.assertIn("return device == WCN7850_DEVICE || device == PEACH_DEVICE", out)
        self.assertIn("alt = \"bd_p81.elf\"", out)
        self.assertIn("alt = \"m3.bin\"", out)
        self.assertIn("uses fw/%s instead", out)
        self.assertEqual(out, apply_kernel.mhi_pcie(out))

    def test_mhi_pcie_upgrades_existing_k90_guard(self):
        old = MHI_PCIE.replace(
            "\t\tif (power && ep_alive && (ep_bar0 & ~0xfu) == 0 && (ep_bar0 & 0x7) == 4) {\n",
            "\t\t/* The BAR/MSI setup below is specific to WCN7850. */\n"
            "\t\tif (power && ep_alive && ep_device == WCN7850_DEVICE &&\n"
            "\t\t    (ep_bar0 & ~0xfu) == 0 && (ep_bar0 & 0x7) == 4) {\n",
        )
        out = apply_kernel.mhi_pcie(old)
        self.assertIn("wcn7850_family_device(ep_device) &&", out)
        self.assertNotIn("ep_device == WCN7850_DEVICE", out)

    def test_other_transforms(self):
        ssc_out = apply_kernel.ssc(SSC)
        self.assertIn("plen % 4u != 0) return;", ssc_out)
        self.assertEqual(ssc_out, apply_kernel.ssc(ssc_out))
        self.assertIn("fw/%s absent; using", apply_kernel.mhi_fw(MHI_FW))
        self.assertIn("which = fallback", apply_kernel.mhi_fw(MHI_FW))
        self.assertIn('mhi_pcie_radio_file("m3.bin"', apply_kernel.mhi_wlfw(MHI_WLFW))
        self.assertIn("mhi_pcie_radio_device", apply_kernel.mhi_private(MHI_PRIVATE))
        self.assertIn("lx_os_radio_device", apply_kernel.annibale_lx(ANNIBALE_LX))
        self.assertIn("unsigned lx_os_radio_device(void);", apply_kernel.lx_header(LX_HEADER))
        lx_out = apply_kernel.lx_pci(LX_PCI)
        self.assertIn("#define PEACH_DEVICE\t\t0x110e", lx_out)
        self.assertIn("device_id = lx_os_radio_device();", lx_out)
        self.assertIn("ab->id.device = device_id;", lx_out)
        self.assertNotIn("ab->id.device = WCN7850_DEVICE;", lx_out)
        self.assertEqual(lx_out, apply_kernel.lx_pci(lx_out))

    def test_full_apply_tree_is_idempotent(self):
        files = {
            "xnu/files/bsd/dev/annibale/annibale_sensors_ssc.inc": SSC,
            "xnu/files/bsd/dev/mhi/mhi_pcie.c": MHI_PCIE,
            "xnu/files/bsd/dev/mhi/mhi_pcie_private.h": MHI_PRIVATE,
            "xnu/files/bsd/dev/mhi/mhi_pcie_fw.c": MHI_FW,
            "xnu/files/bsd/dev/mhi/mhi_pcie_wlfw.c": MHI_WLFW,
            "xnu/files/bsd/dev/annibale/annibale_lx.c": ANNIBALE_LX,
            "xnu/files/bsd/sys/annibale_lx.h": LX_HEADER,
            "xnu-src/xnu-12377.121.6/bsd/dev/annibale/annibale_sensors_ssc.inc": SSC,
            "xnu-src/xnu-12377.121.6/bsd/dev/mhi/mhi_pcie.c": MHI_PCIE,
            "xnu-src/xnu-12377.121.6/bsd/dev/mhi/mhi_pcie_private.h": MHI_PRIVATE,
            "xnu-src/xnu-12377.121.6/bsd/dev/mhi/mhi_pcie_fw.c": MHI_FW,
            "xnu-src/xnu-12377.121.6/bsd/dev/mhi/mhi_pcie_wlfw.c": MHI_WLFW,
            "xnu-src/xnu-12377.121.6/bsd/dev/annibale/annibale_lx.c": ANNIBALE_LX,
            "xnu-src/xnu-12377.121.6/bsd/sys/annibale_lx.h": LX_HEADER,
            "wifi/lx/ath12k/lx_pci.c": LX_PCI,
        }
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for relative, contents in files.items():
                path = root / relative
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(contents, encoding="utf-8", newline="\n")
            apply_kernel.apply_tree(root)
            first = {name: (root / name).read_bytes() for name in files}
            apply_kernel.apply_tree(root)
            second = {name: (root / name).read_bytes() for name in files}
        self.assertEqual(first, second)
        self.assertIn(b"0x110e", first["xnu/files/bsd/dev/mhi/mhi_pcie.c"])
        self.assertIn(b"PEACH_DEVICE", first["wifi/lx/ath12k/lx_pci.c"])


if __name__ == "__main__":
    unittest.main()
