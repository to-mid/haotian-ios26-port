from pathlib import Path
import re
import subprocess
import sys
import tempfile

directory = Path(sys.argv[1])
dcs = (directory / 'MiniFramebufferDCS.inc').read_text()
backlight = (directory / 'MiniAppleARMBacklight.cpp').read_text()
declarations = '\n'.join(re.findall(r'^static uint32_t (?:o2Dcs|kBLValue)\w+ = \w+;', dcs + '\n' + backlight, re.M))
clamp = next(line for line in dcs.splitlines() if 'value = value == 0' in line)
restore = dcs.split('uint32_t saved_v = o2DcsMax;')[1].split('dcs_write(saved_v, true);')[0]
start = dcs.split('dcs_start(void)\n{')[1].split('if (gDcs == 0)')[0]
service = backlight.split('MiniAppleARMBacklightStart(IOService * provider)\n{')[1].split('AppleARMBacklight * backlight')[0]
fallback = backlight.split('if (!restored) {')[1].split('}')[0]
program = '''
#include <cassert>
#include <cstdint>
#include <cstring>
static uint32_t board;
static bool PE_parse_boot_argn(const char *key, uint32_t *value, unsigned size) {
    assert(!strcmp(key, "fb_haotian") && size == 4);
    *value = board;
    return true;
}
static bool annibale_backlight_load(uint32_t *, void *) { return true; }
''' + declarations + '''
static uint32_t limit(uint32_t value) { ''' + clamp + ''' return value; }
static uint32_t load(uint32_t saved_v) { ''' + restore + ''' return saved_v; }
int main() {
    for (board = 0; board < 2; board++) {
        { ''' + start + ''' }
        { ''' + service + ''' }
        uint32_t saved_v, saved_mn;
        const uint32_t kBLMilliNitsMin = 5000, kBLMilliNitsMax = 400000;
        ''' + fallback + '''
        assert(limit(0) == 0 && limit(1) == (board ? 15u : 5u));
        assert(limit(9999) == (board ? 5460u : 6750u));
        assert(kBLValueMin == limit(1) && kBLValueMax == limit(9999));
        assert(load(900) == 900 && load(6750) == (board ? 614u : 6750u));
        assert(saved_v == load(1) && saved_mn == (board ? 48453u : 400000u));
    }
}
'''
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / 'limits'
    subprocess.run(['clang++', '-std=c++17', '-Wall', '-Werror', '-x', 'c++', '-', '-o', binary],
                   input=program, text=True, check=True)
    subprocess.run([binary], check=True)
print('PASS: O2 / K90 brightness, lock and restore')
