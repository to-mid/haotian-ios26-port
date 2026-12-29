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
for tree in ('xnu/files', 'xnu-src/xnu-12377.121.6'):
    if (root / tree).is_dir():
        source = (root / tree / 'bsd/dev/annibale/annibale_lx.c').read_text()
        begin = source.index('void\nlx_os_tell(')
        diagnostics.append(source[begin:source.index('\n}', begin) + 2])
        apple = (root / tree / 'bsd/dev/annibale/annibale_apple80211.c').read_text()
        begin = apple.index('static bool\npeach_discovery(')
        policies.append(apple[begin:apple.index('static int\nset_scan(', begin)])
assert len(set(diagnostics)) == 1
assert len(set(policies)) == 1
test = r'''
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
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
apple80211: PEACH join stage=disconnected
'''
with tempfile.TemporaryDirectory() as directory:
    binary = Path(directory) / 'station'
    subprocess.run(['clang', '-Wall', '-Wextra', '-Werror', '-x', 'c', '-', '-o', binary],
                   input=test, text=True, check=True)
    for mode in range(9):
        output = subprocess.check_output([binary, str(mode)], text=True)
        assert output == ('' if mode == 8 else expected), (mode, output)
