"""Apply PEACH station recovery after the firmware and scan overlays."""
from pathlib import Path
import sys


def replace_once(text, original, updated):
    if text.count(original) != 1:
        raise ValueError(f'unexpected station source: {original[:64]}')
    return text.replace(original, updated)


def scan(text):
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
        return text
    anchor = 'lx_os_tell(const char *text)\n{'
    return replace_once(text, anchor, anchor + r'''
	if (mhi_pcie_radio_device() == 0x110e) {
		static const char *const prefixes[] = {
			"lx: THE ACCESS POINT DEAUTHENTICATES US, reason ",
			"lx: THE ACCESS POINT DISASSOCIATES US, reason ",
			"PEACH first scan retry result="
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
			if (index == 2) {
				printf("apple80211: PEACH first scan retry result=%u\n", value);
			} else {
				printf("apple80211: PEACH disconnect type=%s reason=%u\n", index ? "disassoc" : "deauth", value);
			}
			break;
		}
	}''')


def apply(root):
    station = root / 'wifi/lx/src/lx_join.c'
    edits = {station: scan(station.read_text())}
    for directory in (root / 'xnu/files', root / 'xnu-src/xnu-12377.121.6'):
        if directory.is_dir():
            path = directory / 'bsd/dev/annibale/annibale_lx.c'
            edits[path] = report(path.read_text())
    for path, content in edits.items():
        path.write_text(content)


if __name__ == '__main__':
    apply(Path(sys.argv[1]))
