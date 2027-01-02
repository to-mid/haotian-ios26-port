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
		if (strcmp(text, "PEACH deferred frame processed\n") == 0) {
			printf("apple80211: PEACH deferred frame processed\n");
		}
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


def power_subscription(text):
    if 'peach_subscribe_power(' in text:
        return text
    anchor = 'static int\nset_scan('
    text = replace_once(text, anchor, r'''static bool peach_power_pending;

static bool
peach_subscribe_power(const uint8_t mask[32])
{
	if (!peach_power_pending || (!mask[0] && !(mask[1] & 1))) { return false; }
	peach_power_pending = false;
	return annibale_sta_powered();
}

''' + anchor)
    anchor = '\t\t\tevent_filter_set = true;\n\t\t\tlck_mtx_unlock(&apple80211_lock);'
    text = replace_once(text, anchor, r'''			event_filter_set = true;
			bool sync_power = peach_subscribe_power(mask);
			lck_mtx_unlock(&apple80211_lock);
			if (sync_power && annibale_sta_powered()) {
				struct apple80211_power_changed power = { .version = 1, .state = 1 };
				post(EVENT_POWER_CHANGED, &power, sizeof(power));
				printf("apple80211: PEACH initial power sync requested\n");
			}''')
    anchor = '\t\tpost(EVENT_POWER_CHANGED, &power, sizeof(power));\n\t\tbreak;'
    return replace_once(text, anchor, r'''		if (mhi_pcie_radio_device() == 0x110e) {
			lck_mtx_lock(&apple80211_lock);
			peach_power_pending = status == 1 && !event_filter_set;
			lck_mtx_unlock(&apple80211_lock);
		}
''' + anchor)


def station_queue(text):
    if 'PEACH join kept queued scans=' in text:
        return text
    anchor = '\tasked_join = true;\n\tasked_scans_count = 0;\n\tasked_leave = false;'
    text = replace_once(text, anchor, r'''	asked_join = true;
	unsigned queued = asked_scans_count;
	asked_leave = false;''')
    anchor = '\tasked_leave = false;\n\tlck_mtx_unlock(&sta_lock);\n\tthread_wakeup((event_t)&sta_ops);'
    text = replace_once(text, anchor, anchor + r'''
	if (queued) {
		printf("apple80211: PEACH join kept queued scans=%u\n", queued);
	}''')
    return replace_once(text, 'while (sta_ops == ops && !asked_leave && !asked_power) {',
                        'while (sta_ops == ops && !asked_leave && !asked_power && !asked_join && !asked_scans_count) {')


def peer_setup(text):
    if 'radio->peach_configuring' in text:
        return text
    anchor = '\tradio->reached = IEEE80211_STA_ASSOC;'
    text = replace_once(text, anchor, '''\tlx_os_lock();
\tradio->peach_configuring = lx_os_radio_device() == 0x110e;
\tradio->reached = IEEE80211_STA_ASSOC;
\tlx_os_unlock();''')
    anchor = '\tlx_os_lock();\n\tif (radio->pending_eapol_len != 0) {'
    text = replace_once(text, anchor, '''\tlx_os_lock();
\tbool deferred = radio->peach_configuring && radio->pending_eapol_len != 0;
\tfor (unsigned drained = 0; drained < 4 && radio->pending_eapol_len != 0; drained++) {''')
    anchor = '''\t\tlx_handshake_message(radio, pending, pending_len);
\t} else {
\t\tlx_os_unlock();
\t}'''
    return replace_once(text, anchor, '''\t\tlx_handshake_message(radio, pending, pending_len);
\t\tlx_os_lock();
\t}
\tradio->pending_eapol_len = 0;
\tradio->peach_configuring = false;
\tlx_os_unlock();
\tif (deferred) { lx_tell("PEACH deferred frame processed\\n"); }''')


def receive(text):
    if 'radio->peach_configuring' in text:
        return text
    start = text.index('\t\tif (radio->reached < IEEE80211_STA_ASSOC && skb->len <= sizeof(radio->pending_eapol)) {')
    stop = text.index('\t\tlx_handshake_message(radio, skb->data, skb->len);', start)
    return text[:start] + '''\t\tif (lx_os_radio_device() == 0x110e) {
\t\t\tlx_os_lock();
\t\t\tif (radio->reached < IEEE80211_STA_ASSOC || radio->peach_configuring) {
\t\t\t\tif (skb->len <= sizeof(radio->pending_eapol) && radio->sta != NULL &&
\t\t\t\t    memcmp(skb->data + 6, radio->target.address, ETH_ALEN) == 0) {
\t\t\t\t\tmemcpy(radio->pending_eapol, skb->data, skb->len);
\t\t\t\t\tradio->pending_eapol_len = skb->len;
\t\t\t\t}
\t\t\t\tlx_os_unlock();
\t\t\t\treturn;
\t\t\t}
\t\t\tlx_os_unlock();
\t\t} else ''' + text[start:stop].lstrip() + text[stop:]


def network(text):
    if 'PEACH IPv4 status=' in text:
        return text
    anchor = '#include <sys/systm.h>'
    text = replace_once(text, anchor, anchor + '\n#include "../mhi/mhi_pcie_private.h"')
    anchor = 'static void\nnet_thread('
    text = replace_once(text, anchor, r'''static void
peach_address_status(void)
{
	ifaddr_t *__null_terminated addresses = NULL;
	unsigned status = 0;
	if (net_ifp == NULL || !net_link_up || !net_link->wireless || mhi_pcie_radio_device() != 0x110e) { return; }
	int error = ifnet_get_address_list_family(net_ifp, &addresses, AF_INET);
	if (error != 0 && error != ENXIO) { status = 3; }
	for (unsigned index = 0; addresses != NULL && addresses[index] != NULL; index++) {
		struct sockaddr_in address = { 0 };
		if (ifaddr_address(addresses[index], (struct sockaddr *)&address, sizeof(address)) != 0) { status = 3; continue; }
		uint32_t value = ntohl(address.sin_addr.s_addr);
		if (value == 0) { continue; }
		if ((value >> 16) == 0xa9fe) { status = 1; continue; }
		status = 2;
		break;
	}
	if (addresses != NULL) { ifnet_free_address_list(addresses); }
	printf("net: PEACH IPv4 status=%u\n", status);
}

''' + anchor)
    anchor = '\tnet_link_event(net_ifp, up ? KEV_DL_LINK_ON : KEV_DL_LINK_OFF);'
    text = replace_once(text, anchor, anchor + '\n\tif (up && net_link->wireless) { thread_wakeup((event_t)&net_count); }')
    anchor = 'THREAD_UNINT, 60000, NSEC_PER_MSEC'
    text = replace_once(text, anchor, 'THREAD_UNINT, net_link != NULL && net_link_up && net_link->wireless && tick <= 20 ? 10000 : 60000, NSEC_PER_MSEC')
    anchor = '\t\t\tthread_block(THREAD_CONTINUE_NULL);'
    return replace_once(text, anchor, anchor + '\n\t\t\tpeach_address_status();')


def wlan_registry(text):
    if 'publishWLANNode(' in text:
        return text
    anchor = '#include <IOKit/IOPlatformExpert.h>'
    text = replace_once(text, anchor, anchor + '\n#include <IOKit/IODeviceTreeSupport.h>')
    anchor = 'void\nAnnibaleWLANStart('
    text = replace_once(text, anchor, r'''extern "C" uint32_t mhi_pcie_radio_device(void);

static void
publishWLANNode(const uint8_t *address)
{
	if (mhi_pcie_radio_device() != 0x110e || address == NULL) { return; }
	IORegistryEntry *existing = IORegistryEntry::fromPath("/wlan", gIODTPlane);
	if (existing != NULL) {
		existing->release();
		return;
	}
	IORegistryEntry *root = IORegistryEntry::fromPath("/", gIODTPlane);
	if (root == NULL) { return; }
	IORegistryEntry *node = new IORegistryEntry;
	if (node != NULL && node->init()) {
		node->setName("wlan", gIODTPlane);
		node->setName("wlan");
		OSData *mac = OSData::withBytes(address, 6);
		if (mac != NULL) {
			node->setProperty("local-mac-address", mac);
			mac->release();
		}
		if (node->attachToParent(root, gIODTPlane)) {
			IOLog("AnnibaleWLAN: wlan device tree node published\n");
		}
	}
	OSSafeReleaseNULL(node);
	root->release();
}

''' + anchor)
    anchor = '\t} else {\n\t\twlan->release();\n\t}\n\tcontroller->release();'
    return replace_once(text, anchor, anchor.replace('wlan->release();', 'publishWLANNode(address);\n\t\twlan->release();'))


def apply(root):
    station = root / 'wifi/lx/src/lx_join.c'
    header = station.with_name('lx_80211.h')
    frames = station.with_name('lx_80211.c')
    edits = {station: peer_setup(scan(station.read_text())), frames: receive(frames.read_text())}
    fields = header.read_text()
    if 'bool peach_configuring;' not in fields:
        edits[header] = replace_once(fields, '\tunsigned pending_eapol_len;',
                                     '\tbool peach_configuring;\n\tunsigned pending_eapol_len;')
    for directory in (root / 'xnu/files', root / 'xnu-src/xnu-12377.121.6'):
        if directory.is_dir():
            path = directory / 'bsd/dev/annibale/annibale_lx.c'
            edits[path] = report(path.read_text())
            apple = path.with_name('annibale_apple80211.c')
            edits[apple] = power_subscription(discovery(apple.read_text()))
            queue = path.with_name('annibale_sta.c')
            edits[queue] = station_queue(queue.read_text())
            net = path.with_name('annibale_net.c')
            edits[net] = network(net.read_text())
            wlan = directory / 'iokit/Kernel/AnnibaleWLAN.cpp'
            edits[wlan] = wlan_registry(wlan.read_text())
    for path, content in edits.items():
        path.write_text(content)


if __name__ == '__main__':
    apply(Path(sys.argv[1]))
