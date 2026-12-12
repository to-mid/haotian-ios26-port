/*
 * Xiaomi 15 Pro (haotian) panel mode switch.
 *
 * Android's qcom,mdss_dsi_o2_42_02_0a_dsc_cmd DTB uses the following DCS
 * sequence for wqhd_normal_120hz_index_01. Software pacing does not prove
 * the panel mode. Keep this path opt-in: fb_mode=120 is required, and log
 * the hardware frame count after sending the sequence.
 */

static TUNABLE(uint32_t, gPanelMode, "fb_mode", 0);

static bool
haotian_panel_mode_120(void)
{
	/* Short packet: LAST | type << 16 | data1 << 8 | data0.
	 * Same embedding as dcs_read's 0x80370002; no LONG bit or payload word.
	 * dcs_send pads the FIFO to a word pair; DMA length remains 4 bytes.
	 */
	static const uint32_t packets[] = {
		0x8015006du, /* DCS 6d 00 */
		0x8015146fu, /* DCS 6f 14 */
		0x80156635u, /* DCS 35 66 */
		0x8015046fu, /* DCS 6f 04 */
		0x80150035u, /* DCS 35 00 */
	};
	uint32_t before, frames;
	uint64_t began, elapsed_ns;

	if (gPanelMode != 120) {
		return true;
	}
	for (unsigned i = 0; i < sizeof(packets) / sizeof(packets[0]); i++) {
		struct dcs_regs b, a;
		dcs_snap(&b);
		const char *why = dcs_send(&packets[i], 1, 4);
		dcs_snap(&a);
		if (why == NULL) {
			why = dcs_problem(&b, &a);
		}
		if (why != NULL) {
			IOLog("MiniIOMobileFramebuffer: panel mode 120: packet %u failed: %s\n", i, why);
			return false;
		}
		IODelay(100);
	}
	IOSleep(20);
	before = dcs_frames();
	began = mach_absolute_time();
	IOSleep(100);
	frames = dcs_frames() - before;
	absolutetime_to_nanoseconds(mach_absolute_time() - began, &elapsed_ns);
	IOLog("MiniIOMobileFramebuffer: panel mode 120: DCS 6d00 sequence sent; INTF1 frames +%u in %llu us\n",
		frames, elapsed_ns / NSEC_PER_USEC);
	if (frames == 0) {
		IOLog("MiniIOMobileFramebuffer: panel mode 120: INTF1 frames stopped\n");
		return false;
	}
	return true;
}
