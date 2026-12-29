from pathlib import Path
import subprocess
import sys
import tempfile


root = Path(sys.argv[1])
station = (root / 'wifi/lx/src/lx_join.c').read_text()
start = station.index('static int\nboundary_scan(')
stop = station.index('static void\nboundary_heard(', start)
diagnostics = []
policies = []
queues = []
for tree in ('xnu/files', 'xnu-src/xnu-12377.121.6'):
    if (root / tree).is_dir():
        source = (root / tree / 'bsd/dev/annibale/annibale_lx.c').read_text()
        begin = source.index('void\nlx_os_tell(')
        diagnostics.append(source[begin:source.index('\n}', begin) + 2])
        apple = (root / tree / 'bsd/dev/annibale/annibale_apple80211.c').read_text()
        begin = apple.index('static bool\npeach_discovery(')
        policies.append(apple[begin:apple.index('static int\nset_scan(', begin)])
        queue = (root / tree / 'bsd/dev/annibale/annibale_sta.c').read_text()
        functions = []
        for signature in ('static bool\nsta_wait_for_join_retry(', 'int\nannibale_sta_ask_scan(',
                          'int\nannibale_sta_ask_join(', 'int\nannibale_sta_ask_power('):
            begin = queue.index(signature)
            functions.append(queue[begin:queue.index('\n}', begin) + 2])
        queues.append('\n'.join(functions))
assert len(set(diagnostics)) == 1
assert len(set(policies)) == 1
assert len(set(queues)) == 1
queue_test = r'''
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <strings.h>
struct annibale_sta_ops { int unused; } ops;
struct annibale_sta_join { unsigned ssid_length; } standing, fallback, asked_join_what;
struct annibale_sta_scan { unsigned sequence; };
static const struct annibale_sta_ops *sta_ops = &ops;
static bool sta_on = true, asked_leave, asked_join, asked_power, asked_power_on, power_report_pending;
enum { ASKED_SCANS_MOST = 8 };
static struct annibale_sta_scan asked_scans[ASKED_SCANS_MOST];
static unsigned asked_scans_head = 6, asked_scans_count, sta_lock, now;
#define lck_mtx_lock(lock) assert(!(*(lock))++)
#define lck_mtx_unlock(lock) assert((*(lock))-- == 1)
#define thread_wakeup(event) assert(!sta_lock)
#define clock_interval_to_deadline(ms, units, deadline) (*(deadline) = now + (ms))
#define mach_absolute_time() now
#define lck_mtx_sleep_deadline(lock, mode, event, flags, deadline) (now = (deadline))
''' + queues[0] + r'''
int main(void) {
    struct annibale_sta_join join = { .ssid_length = 1 };
    struct annibale_sta_scan scan = {0};
    assert(sta_wait_for_join_retry(&ops) && now == 350);
    for (unsigned index = 0; index < ASKED_SCANS_MOST; index++) {
        scan.sequence = index;
        assert(!annibale_sta_ask_scan(&scan));
    }
    assert(!sta_wait_for_join_retry(&ops));
    assert(!annibale_sta_ask_join(&join));
    assert(asked_join && asked_scans_count == ASKED_SCANS_MOST);
    assert(annibale_sta_ask_scan(&scan) == EBUSY);
    for (unsigned index = 0; index < ASKED_SCANS_MOST; index++) {
        assert(asked_scans[(asked_scans_head + index) % ASKED_SCANS_MOST].sequence == index);
    }
    assert(!annibale_sta_ask_power(false));
    assert(!asked_scans_count && !asked_join && !sta_on);
    assert(annibale_sta_ask_scan(&scan) == ENETDOWN);
    assert(!annibale_sta_ask_power(true));
    asked_power = false;
    assert(!annibale_sta_ask_join(&join));
    assert(!sta_wait_for_join_retry(&ops) && now == 350 && !sta_lock);
}
'''
with tempfile.TemporaryDirectory() as directory:
    binary = Path(directory) / 'queue'
    subprocess.run(['clang', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined',
                    '-x', 'c', '-', '-o', binary], input=queue_test, text=True, check=True)
    subprocess.run([binary], check=True)
test = r'''
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
static bool powered;
static bool annibale_sta_powered(void) { return powered; }
struct annibale_sta_scan { unsigned char ssid[32]; unsigned ssid_length, frequency_count, dwell_ms, frequencies[64]; bool passive; };
struct apple80211_scan_request { unsigned scan_type, flags, ssid_length, name_count, dwell_ms, channel_count; unsigned char bssid[6]; };
struct lx_radio { bool registered, joined; unsigned scan, heard_count, frames; };
static struct lx_radio device = { .registered = true }, *the_radio = &device;
static struct annibale_sta_scan request = { .ssid_length = 3, .passive = true };
static unsigned calls, pauses, locks, mode;
static unsigned lx_os_radio_device(void) { return mode == 8 ? 0x1107 : 0x110e; }
static unsigned mhi_pcie_radio_device(void) { return lx_os_radio_device(); }
static int lx_station_up(struct lx_radio *radio) { assert(radio == &device); return 0; }
static void lx_os_lock(void) { assert(!locks); locks++; }
static void lx_os_unlock(void) { assert(locks == 1); locks--; }
static unsigned long long lx_os_nanoseconds(void) { return calls * (mode == 3 ? 1000000000ull : 140000000ull); }
static void lx_pause_ms(unsigned delay) { assert(!locks && delay == 250); pauses++; }
static void lx_tell(const char *format, ...) { (void)format; }
static void annibale_wifi_tell(const char *format, ...) { (void)format; }
static int lx_scan(struct lx_radio *radio, const unsigned char *name, unsigned length, bool passive,
                   const struct annibale_sta_scan *what) {
    assert(!locks && what == &request && name == request.ssid && length == 3 && passive);
    calls++;
    radio->scan = mode == 2 ? 1 : 3;
    if (mode == 4) return EBUSY;
    if (mode == 5 || (mode == 0 && calls == 2)) return 0;
    return ETIMEDOUT;
}
''' + station[start:stop] + policies[0] + diagnostics[0] + r'''
int main(int argc, char **argv) {
    uint8_t mask[32] = {0};
    powered = true;
    mask[1] = 1;
    assert(!peach_subscribe_power(mask));
    peach_power_pending = true;
    mask[1] = 2;
    assert(!peach_subscribe_power(mask) && peach_power_pending);
    mask[1] = 1;
    assert(peach_subscribe_power(mask));
    assert(!peach_subscribe_power(mask));
    peach_power_pending = true;
    mask[0] = 1;
    mask[1] = 0;
    assert(peach_subscribe_power(mask));
    peach_power_pending = true;
    powered = false;
    assert(!peach_subscribe_power(mask) && !peach_power_pending);
    struct apple80211_scan_request asked = {.scan_type=1, .flags=0x20, .channel_count=13};
    struct annibale_sta_scan full = {.frequency_count=13};
    for (unsigned index=0; index<13; index++) full.frequencies[index] = 2472 - index * 5;
    assert(peach_discovery(&asked, &full));
    asked.name_count = 1;
    assert(!peach_discovery(&asked, &full));
    asked.name_count = 0;
    asked.scan_type = 2;
    assert(!peach_discovery(&asked, &full));
    asked.scan_type = 1;
    asked.bssid[5] = 0xff;
    assert(!peach_discovery(&asked, &full));
    memset(asked.bssid, 0xff, 6);
    assert(peach_discovery(&asked, &full));
    full.frequencies[0] = 2412;
    assert(!peach_discovery(&asked, &full));
    full.frequencies[0] = 5180;
    assert(!peach_discovery(&asked, &full));
    assert(argc == 2);
    mode = atoi(argv[1]);
    device.joined = mode == 6;
    device.heard_count = mode == 7;
    int result = boundary_scan(&request);
    assert(result == (mode == 4 ? EBUSY : mode == 0 || mode == 5 ? 0 : ETIMEDOUT));
    assert(pauses == (mode < 2 || mode == 7) && calls == 1 + pauses);
    lx_os_tell("lx: THE ACCESS POINT DEAUTHENTICATES US, reason 15\n");
    lx_os_tell("lx: THE ACCESS POINT DISASSOCIATES US, reason 8\n");
    lx_os_tell("PEACH first scan retry result=0\n");
    lx_os_tell("PEACH first scan retry result=65536\n");
    lx_os_tell("PEACH join progress=1\n");
    lx_os_tell("PEACH join progress=3\n");
    lx_os_tell("PEACH deferred frame processed\n");
    lx_os_tell("lx: THE ACCESS POINT DEAUTHENTICATES US, reason 15 extra\n");
    lx_os_tell("lx: THE HANDSHAKE DID NOT COME THROUGH: shown us the door\n");
    mode = 1;
    unsigned before = calls;
    assert(boundary_scan(&request) == ETIMEDOUT && calls == before + 1);
}
'''
expected = '''apple80211: PEACH disconnect type=deauth reason=15
apple80211: PEACH disconnect type=disassoc reason=8
apple80211: PEACH first scan retry result=0
apple80211: PEACH join progress=1
apple80211: PEACH deferred frame processed
apple80211: PEACH join stage=disconnected
'''
with tempfile.TemporaryDirectory() as directory:
    binary = Path(directory) / 'station'
    subprocess.run(['clang', '-Wall', '-Wextra', '-Werror', '-x', 'c', '-', '-o', binary],
                   input=test, text=True, check=True)
    for mode in range(9):
        output = subprocess.check_output([binary, str(mode)], text=True)
        assert output == ('' if mode == 8 else expected), (mode, output)

frames = (root / 'wifi/lx/src/lx_80211.c').read_text()
begin = frames.index('static void\nethernet_received(')
receiver = frames[begin:frames.index('\n}', begin) + 2]
begin = station.index('\tlx_os_lock();\n\tbool deferred =')
drain = station[begin:station.index('\n\n', begin)]
net = (root / 'xnu/files/bsd/dev/annibale/annibale_net.c').read_text()
begin = net.index('static void\npeach_address_status(')
address_status = net[begin:net.index('\n}', begin) + 2]
checks = r'''
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <arpa/inet.h>
#define ETH_ALEN 6
#define IEEE80211_STA_ASSOC 3
#define __null_terminated
struct lx_radio {
    unsigned reached, pending_eapol_len, received, received_group;
    unsigned char pending_eapol[256];
    struct { unsigned char address[6]; } target;
    bool peach_configuring, joined;
    void *sta;
};
struct sk_buff { unsigned len; unsigned char data[300]; };
static unsigned locks, handled, events, device_id=0x110e;
static unsigned lx_os_radio_device(void) { return device_id; }
static unsigned mhi_pcie_radio_device(void) { return device_id; }
static void lx_os_lock(void) { assert(!locks); locks++; }
static void lx_os_unlock(void) { assert(locks==1); locks--; }
static void lx_tell(const char *text) { assert(!locks && strstr(text,"deferred")); events++; }
static void lx_os_net_input(const unsigned char *data, unsigned size) { (void)data; (void)size; assert(false); }
static void lx_handshake_message(struct lx_radio *radio, const unsigned char *data, unsigned size) {
    assert(!locks && size==64 && data[6]==1);
    handled++;
    if (handled==1) radio->pending_eapol_len = 64;
}
''' + receiver + '\nstatic void settle(struct lx_radio *radio) {\n' + drain + r'''
}
typedef struct sockaddr_in *ifaddr_t;
static bool net_link_up = true;
static struct { bool wireless; } link_info = {true}, *net_link = &link_info;
static int result;
static void *net_ifp = &link_info;
static struct sockaddr_in first, second;
static ifaddr_t entries[] = {&first,&second,NULL};
static int ifnet_get_address_list_family(void *interface, ifaddr_t **list, int family) {
    assert(interface==net_ifp && family==AF_INET);
    if (!result) *list=entries;
    return result;
}
static int ifaddr_address(ifaddr_t item, struct sockaddr *out, unsigned size) {
    assert(size==sizeof(*item)); memcpy(out,item,size); return 0;
}
static void ifnet_free_address_list(ifaddr_t *list) { assert(list==entries); }
''' + address_status + r'''
int main(void) {
    struct lx_radio radio = {.reached=3, .peach_configuring=true, .target.address={1}};
    radio.sta=&radio;
    struct sk_buff packet = {.len=64, .data={[12]=0x88,[13]=0x8e}};
    ethernet_received(&radio,&packet);
    assert(!radio.pending_eapol_len && !handled && !locks);
    packet.data[6]=1;
    packet.len=257;
    ethernet_received(&radio,&packet);
    assert(!radio.pending_eapol_len && !handled && !locks);
    packet.len=64;
    ethernet_received(&radio,&packet);
    assert(radio.pending_eapol_len==64 && !handled && !locks);
    settle(&radio);
    assert(!radio.pending_eapol_len && handled==2 && events==1 && !locks && !radio.peach_configuring);
    ethernet_received(&radio,&packet);
    assert(handled==3 && !locks);
    settle(&radio);
    assert(events==1 && !locks);
    result=ENXIO; peach_address_status();
    result=0; first.sin_addr.s_addr=htonl(0xa9fe0001); peach_address_status();
    second.sin_addr.s_addr=htonl(0xc0000201); peach_address_status();
    result=ENOMEM; peach_address_status();
    device_id=0x1107; peach_address_status();
    return 0;
}
'''
with tempfile.TemporaryDirectory() as directory:
    binary = Path(directory) / 'peer'
    subprocess.run(['clang', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-x', 'c', '-', '-o', binary],
                   input=checks, text=True, check=True)
    assert subprocess.check_output([binary], text=True) == ''.join(f'net: PEACH IPv4 status={status}\n' for status in range(4))

wlan = (root / 'xnu/files/iokit/Kernel/AnnibaleWLAN.cpp').read_text()
begin = wlan.index('static void\npublishWLANNode(')
registry = wlan[begin:wlan.index('\n}', begin) + 2]
assert wlan.index('if (publish(wlan, controller,') < wlan.index('publishWLANNode(address);')
registry_test = r'''
#include <cassert>
#include <cstdint>
#include <cstring>
static int gIODTPlane, attached, reported, live;
static unsigned device = 0x110e;
static bool exists, root_present = true;
static uint8_t expected[6] = {2,1,2,3,4,5};
static unsigned mhi_pcie_radio_device() { return device; }
static void IOLog(const char *) { reported++; }
struct OSData {
    static OSData *withBytes(const uint8_t *data, unsigned length) {
        assert(length==6 && !memcmp(data,expected,6)); return new OSData;
    }
    void release() { delete this; }
};
struct IORegistryEntry {
    IORegistryEntry() { live++; }
    static IORegistryEntry *fromPath(const char *path, int) {
        bool found = !strcmp(path,"/wlan") ? exists : root_present;
        return found ? new IORegistryEntry : nullptr;
    }
    bool init() { return true; }
    void setName(const char *name, int = 0) { assert(!strcmp(name,"wlan")); }
    void setProperty(const char *name, OSData *data) { assert(data && !strcmp(name,"local-mac-address")); }
    bool attachToParent(IORegistryEntry *parent, int) { assert(parent); attached++; return true; }
    void release() { live--; delete this; }
};
#define OSSafeReleaseNULL(object) do { if (object) object->release(); object = nullptr; } while (0)
''' + registry + r'''
int main() {
    publishWLANNode(expected);
    assert(attached==1 && reported==1 && !live);
    exists=true; publishWLANNode(expected);
    exists=false; root_present=false; publishWLANNode(expected);
    root_present=true; publishWLANNode(nullptr);
    device=0x1107; publishWLANNode(expected);
    assert(attached==1 && reported==1 && !live);
}
'''
with tempfile.TemporaryDirectory() as directory:
    binary = Path(directory) / 'registry'
    subprocess.run(['clang++', '-std=c++17', '-Wall', '-Wextra', '-Werror', '-x', 'c++', '-', '-o', binary],
                   input=registry_test, text=True, check=True)
    subprocess.run([binary], check=True)
