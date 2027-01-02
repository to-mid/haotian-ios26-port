from pathlib import Path
import subprocess
import sys
import tempfile
from apply_kernel import transform, INIT, EVENT, EVENT_GUARD

text = transform(Path(sys.argv[1]).read_text())
assert transform(text) == text
assert EVENT + EVENT_GUARD in text
read = text.split('annibale_mic_read(struct uio *uio, int ioflag)\n{')[1]
assert read.index('if (mic_ring == NULL) {\n\t\treturn ENXIO;') < read.index('start_capture_graphs()')
prefix = text.split(INIT)[1].split('\tsay("initializing LPASS')[0]
program = '''
#include <stdint.h>
#include <assert.h>
#include <string.h>
#define say(...) ((void)0)
static int board = -1, entered;
static int PE_parse_boot_argn(const char *name, uint32_t *value, unsigned size) {
    assert(!strcmp(name, "fb_haotian") && size == sizeof(*value));
    *value = board;
    return board >= 0;
}
''' + INIT + prefix + '''
    entered++;
}
int main(void) {
    annibale_mic_init(); assert(entered == 1);
    board = 0; annibale_mic_init(); assert(entered == 2);
    board = 1; annibale_mic_init(); assert(entered == 2);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / 'mic'
    subprocess.run(['clang', '-Wall', '-Werror', '-x', 'c', '-', '-o', binary], input=program, text=True, check=True)
    subprocess.run([binary], check=True)
print('PASS: haotian skips DMIC init, K90 still enters')
