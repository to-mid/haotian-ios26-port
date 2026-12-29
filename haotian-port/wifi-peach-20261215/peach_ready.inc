static uint32_t peach_bw_db, peach_er_db;

static uint32_t
peach_cap_config(uint32_t id)
{
	uint32_t offset = rd(bar + 0x24);
	for (unsigned hop = 0; hop < 64 && offset >= 0x100 && offset <= 0xff8 && !(offset & 3); hop++) {
		uint32_t header = rd(bar + offset);
		if ((header >> 24) == id) {
			return offset + 4;
		}
		offset = (header >> 12) & 0xfff;
	}
	return 0;
}

static bool
peach_ready_config(void)
{
	uint32_t bw = 0, notify = 0, bw_cfg = 0, notify_cfg = 0;
	active_rings = 2;
	if (mhi_pcie_radio_device() == 0x110e) {
		(void)PE_parse_boot_argn("pcie_er2", &bw, sizeof(bw));
		(void)PE_parse_boot_argn("pcie_notify", &notify, sizeof(notify));
	}
	if (bw == 1 || notify == 1) {
		uint32_t chdb = rd(bar + 0x18), erdb = rd(bar + 0x20);
		if (chdb < 0x100 || chdb > BAR_MAP - 128 * 8 || (chdb & 7) ||
		    erdb < 0x100 || erdb > BAR_MAP - EVENT_RINGS * 8 || (erdb & 7)) {
			return false;
		}
		if (bw == 1) {
			bw_cfg = peach_cap_config(3);
			if (!bw_cfg) { return false; }
			peach_bw_db = chdb + 126 * 8;
			peach_er_db = erdb + 2 * 8;
			active_rings = 3;
		}
		if (notify == 1) {
			notify_cfg = peach_cap_config(6);
			if (!notify_cfg) { return false; }
		}
		printf("pcie: PEACH READY: BW cfg %#x, notify cfg %#x\n", bw_cfg, notify_cfg);
	}
	contexts(ctx_pa);
	if (bw_cfg) { wr(bar + bw_cfg, (126u << 25) | (1u << 24) | (2u << 19)); }
	if (notify_cfg) { wr(bar + notify_cfg, (1u << 31) | 124u); }
	return true;
}

static void
peach_bw_poll(void)
{
	if (active_rings != 3 || (rd(bar + 0x48) & 4u)) { return; } /* MHISTATUS.SYSERR */
	uint8_t *context = ctx_va + (CHANNELS + 2) * CTX;
	uint64_t base = ev_pa[2], end = base + ev_len[2], rp, wp;
	memcpy(&rp, context + 28, 8);
	memcpy(&wp, context + 36, 8);
	if (rp < base || rp >= end || (rp - base) % ELEMENT) { return; }
	uint64_t last = (rp == base ? end : rp) - ELEMENT;
	if (last == wp) { return; }
	__builtin_arm_dsb(0xf);
	uint32_t data, type;
	uint8_t *entry = ctx_va + (last - ctx_pa);
	memcpy(&data, entry + 8, 4);
	memcpy(&type, entry + 12, 4);
	memcpy(context + 36, &last, 8);
	__builtin_arm_dsb(0xf);
	wr(bar + peach_er_db + 4, (uint32_t)(last >> 32));
	wr(bar + peach_er_db, (uint32_t)last);
	if (((type >> 16) & 0xff) == 0x50) {
		uint32_t seq = (data >> 8) & 0xff;
		wr(bar + peach_bw_db, 0xf00u | seq);
		printf("pcie: ER2 BW request %u: fixed link, NACK\n", seq);
	}
}
