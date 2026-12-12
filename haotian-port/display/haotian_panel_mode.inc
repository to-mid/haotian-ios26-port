/*
 * Xiaomi 15 Pro (haotian) panel mode switch.
 *
 * Android's qcom,mdss_dsi_o2_42_02_0a_dsc_cmd DTB uses the following DCS
 * sequence for wqhd_normal_120hz_index_01.  The loader leaves this panel in
 * the 60 Hz index on the iOS path, so fb_hz alone only changes software
 * pacing.  Keep this path opt-in: fb_mode=120 is required.
 */

static TUNABLE(uint32_t, gPanelMode, "fb_mode", 0);

static bool
haotian_panel_mode_120(void)
{
	/* Each entry is one embedded DSI FIFO packet: {header, payload+padding}. */
	static const uint32_t packets[][2] = {
		{ 0xc0150002u, 0xffff006du }, /* 15 00 00 00 00 00 02 6d 00 */
		{ 0xc0150002u, 0xffff146fu }, /* 15 00 00 40 00 00 02 6f 14 */
		{ 0xc0150002u, 0xffff6635u }, /* 15 00 00 40 00 00 02 35 66 */
		{ 0xc0150002u, 0xffff046fu }, /* 15 00 00 40 00 00 02 6f 04 */
		{ 0xc0150002u, 0xffff0035u }, /* 15 00 00 00 00 00 02 35 00 */
	};
	uint32_t before = dcs_frames();

	if (gPanelMode != 120) {
		return true;
	}
	for (unsigned i = 0; i < sizeof(packets) / sizeof(packets[0]); i++) {
		const char *why = dcs_send(packets[i], 2, 8);
		if (why != NULL) {
			IOLog("MiniIOMobileFramebuffer: panel mode 120: packet %u failed: %s\n", i, why);
			return false;
		}
		IODelay(100);
	}
	IOSleep(20);
	uint32_t after = dcs_frames();
	IOLog("MiniIOMobileFramebuffer: panel mode 120: DCS 6d00 sequence sent; INTF1 frames %u -> %u\n",
		before, after);
	return true;
}
