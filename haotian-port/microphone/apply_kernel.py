"""Keep the K90 DMIC path off haotian's xiaomi_rsmc tt_bd_sel_gpio."""
from pathlib import Path
import sys

INIT = 'void\nannibale_mic_init(void)\n{\n'
EVENT = 'bool\nannibale_mic_gpr_event(uint32_t src_port, uint32_t dst_port, uint32_t opcode,\n    const void *payload, uint32_t len)\n{\n'
GUARD = '''\tuint32_t haotian = 0;
\tif (PE_parse_boot_argn("fb_haotian", &haotian, sizeof(haotian)) && haotian == 1) {
\t\tsay("haotian: K90 DMIC disabled; WCD939x capture unavailable\\n");
\t\treturn;
\t}
'''
EVENT_GUARD = '\tif (mic_ring == NULL) { return false; }\n'

def transform(text):
    for anchor, guard in [(INIT, GUARD), (EVENT, EVENT_GUARD)]:
        if text.count(anchor) != 1:
            raise ValueError('unexpected microphone source: ' + anchor)
        if anchor + guard not in text:
            text = text.replace(anchor, anchor + guard)
    return text

if __name__ == '__main__':
    root = Path(sys.argv[1])
    trees = [root / 'xnu/files']
    if (root / 'xnu-src').exists():
        trees.append(root / 'xnu-src/xnu-12377.121.6')
    paths = [tree / 'bsd/dev/annibale/annibale_mic.c' for tree in trees]
    changes = {path: transform(path.read_text()) for path in paths}
    for path, text in changes.items():
        path.write_text(text)
