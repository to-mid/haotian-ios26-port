"""Apply the normal brightness range from qcom,mdss_dsi_o2_42_02_0a_dsc_cmd after display-lock."""
from pathlib import Path
import sys

def once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(old)
    return text.replace(old, new)

def limits(text, prefix, minimum, maximum, entry):
    text = once(text, minimum, f'static uint32_t {prefix}Min = 5u;')
    text = once(text, maximum, f'static uint32_t {prefix}Max = 0x1a5eu;\n'
                f'static uint32_t {prefix}Initial = 0x1a5eu;')
    return once(text, entry, entry + f'''\tuint32_t panel_o2 = 0;
\tif (PE_parse_boot_argn("fb_haotian", &panel_o2, sizeof(panel_o2)) && panel_o2 == 1) {{
\t\t{prefix}Min = 0x0fu;
\t\t{prefix}Max = 0x1554u;
\t\t{prefix}Initial = 0x266u;
\t}}
''')

def dcs(text):
    text = limits(text, 'o2Dcs', '#define DCS_PANEL_MIN           5u', '#define DCS_PANEL_MAX           0x1a5eu',
                  'dcs_start(void)\n{\n')
    text = once(text, 'saved_v < 5 ||', 'saved_v < DCS_PANEL_MIN ||')
    text = once(text, '\t\t\tsaved_v = DCS_PANEL_MAX;', '\t\t\tsaved_v = o2DcsInitial;')
    return text.replace('DCS_PANEL_MIN', 'o2DcsMin').replace('DCS_PANEL_MAX', 'o2DcsMax')

def backlight(text):
    text = once(text, '#include "MiniDrivers.h"', '#include <pexpert/pexpert.h>\n#include "MiniDrivers.h"')
    text = limits(text, 'kBLValue', '#define kBLValueMin             5u', '#define kBLValueMax             0x1a5eu',
                  'MiniAppleARMBacklightStart(IOService * provider)\n{\n')
    return once(text, '\t\tsaved_v = kBLValueMax;\n\t\tsaved_mn = kBLMilliNitsMax;',
                '\t\tsaved_v = kBLValueInitial;\n\t\tsaved_mn = kBLMilliNitsMin + (saved_v - kBLValueMin) * '
                '(kBLMilliNitsMax - kBLMilliNitsMin) / (kBLValueMax - kBLValueMin);')

if __name__ == '__main__':
    changes = {}
    for tree in ['xnu/files', 'xnu-src/xnu-12377.121.6']:
        for name, transform in [('MiniFramebufferDCS.inc', dcs), ('MiniAppleARMBacklight.cpp', backlight)]:
            path = Path(sys.argv[1]) / tree / 'iokit/Kernel' / name
            changes[path] = transform(path.read_text())
    for path, text in changes.items():
        path.write_text(text)
