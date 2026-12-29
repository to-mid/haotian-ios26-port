"""Apply PEACH station recovery after the firmware and scan overlays."""
from pathlib import Path
import sys


def replace_once(text, original, updated):
    if text.count(original) != 1:
        raise ValueError(f'unexpected station source: {original[:64]}')
    return text.replace(original, updated)


def scan(text):
    if 'PEACH join progress=' not in text:
        anchor = '\tlx_os_unlock();\n\tif (radio->handshake != LX_WPA_KEYS) {'
        text = replace_once(text, anchor, r'''	unsigned progress = radio->handshake == LX_WPA_ANSWER ? 1 : radio->handshake == LX_WPA_BAD ? 2 : 0;
	lx_os_unlock();
	if (radio->handshake != LX_WPA_KEYS) {
		if (lx_os_radio_device() == 0x110e) {
			lx_tell("PEACH join progress=%u\n", progress);
		}''')
    if 'PEACH first scan retry' in text:
        return text
    anchor = 'boundary_scan(const struct annibale_sta_scan *what)\n{\n'
    text = replace_once(text, anchor, anchor + '\tstatic bool first_scan = true;\n')
    call = '\terror = lx_scan(radio, what->ssid, what->ssid_length <= sizeof(what->ssid) ? what->ssid_length : 0, what->passive, what);'
    return replace_once(text, call, r'''
	unsigned name_length = what->ssid_length <= sizeof(what->ssid) ? what->ssid_length : 0;
	error = lx_scan(radio, what->ssid, name_length, what->passive, what);
	if (first_scan && error == ETIMEDOUT && lx_os_nanoseconds() - began < 1000000000ull &&
	    lx_os_radio_device() == 0x110e) {
		lx_os_lock();
		bool aborted = radio->scan == 3 && !radio->joined;
		lx_os_unlock();
		if (aborted) {
			lx_pause_ms(250);
			error = lx_scan(radio, what->ssid, name_length, what->passive, what);
			lx_tell("PEACH first scan retry result=%d\n", error);
		}
	}
	first_scan = false;'''.lstrip('\n'))


def report(text):
    if 'PEACH disconnect type=' in text:
        if 'PEACH join progress=' not in text:
            raise ValueError('apply station recovery to a fresh kernel tree')
        return text
    anchor = 'lx_os_tell(const char *text)\n{'
    return replace_once(text, anchor, anchor + r'''
	if (mhi_pcie_radio_device() == 0x110e) {
		static const char *const prefixes[] = {
			"lx: THE ACCESS POINT DEAUTHENTICATES US, reason ",
			"lx: THE ACCESS POINT DISASSOCIATES US, reason ",
			"PEACH first scan retry result=",
			"PEACH join progress="
		};
		for (unsigned index = 0; index < sizeof(prefixes) / sizeof(prefixes[0]); index++) {
			size_t length = strlen(prefixes[index]);
			if (strncmp(text, prefixes[index], length) != 0) { continue; }
			const char *digits = text + length;
			unsigned value = 0, count = 0;
			while (count < 5 && digits[count] >= '0' && digits[count] <= '9') {
				value = value * 10 + (unsigned)(digits[count++] - '0');
			}
			if (!count || value > 65535 || digits[count] != '\n' || digits[count + 1] != 0) { break; }
			if (index == 3) {
				if (value <= 2) { printf("apple80211: PEACH join progress=%u\n", value); }
			} else if (index == 2) {
				printf("apple80211: PEACH first scan retry result=%u\n", value);
			} else {
				printf("apple80211: PEACH disconnect type=%s reason=%u\n", index ? "disassoc" : "deauth", value);
			}
			break;
		}
	}''')


def discovery(text):
    if 'peach_discovery(' in text:
        return text
    anchor = 'static int\nset_scan('
    text = replace_once(text, anchor, r'''static bool
peach_discovery(const struct apple80211_scan_request *asked, const struct annibale_sta_scan *what)
{
	if (asked->scan_type != 1 || asked->flags != 0x20 || asked->ssid_length || asked->name_count ||
	    asked->dwell_ms || asked->channel_count != 13 || what->frequency_count != 13) { return false; }
	if (asked->bssid[0] != 0 && asked->bssid[0] != 0xff) { return false; }
	for (unsigned index = 1; index < 6; index++) {
		if (asked->bssid[index] != asked->bssid[0]) { return false; }
	}
	unsigned mask = 0;
	for (unsigned index = 0; index < 13; index++) {
		unsigned frequency = what->frequencies[index];
		if (frequency < 2412 || frequency > 2472 || (frequency - 2412) % 5) { return false; }
		mask |= 1u << ((frequency - 2412) / 5);
	}
	return mask == 0x1fff;
}

''' + anchor)
    anchor = '\t\terror = annibale_sta_ask_scan(what);\n\t\tif (error == 0) {'
    return replace_once(text, anchor, r'''		static bool discovery_done;
		bool expand = !discovery_done && request->req_len == 5528 && mhi_pcie_radio_device() == 0x110e &&
		    peach_discovery(asked, what);
		if (expand) { what->frequency_count = 0; }
		error = annibale_sta_ask_scan(what);
		if (error == 0) {
			if (expand) {
				discovery_done = true;
				printf("apple80211: PEACH initial discovery all enabled channels\n");
			}''')


def apply(root):
    station = root / 'wifi/lx/src/lx_join.c'
    edits = {station: scan(station.read_text())}
    for directory in (root / 'xnu/files', root / 'xnu-src/xnu-12377.121.6'):
        if directory.is_dir():
            path = directory / 'bsd/dev/annibale/annibale_lx.c'
            edits[path] = report(path.read_text())
            apple = path.with_name('annibale_apple80211.c')
            edits[apple] = discovery(apple.read_text())
    for path, content in edits.items():
        path.write_text(content)


if __name__ == '__main__':
    apply(Path(sys.argv[1]))
