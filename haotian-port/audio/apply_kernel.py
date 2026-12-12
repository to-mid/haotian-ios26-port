"""Haotian-only CS35L43 identity groundwork; no speaker playback enabled.

Apply after existing overlays. Kernel source copies are validated before any
write. The old K90 audio route is intercepted before its hardware setup.
Optional haotian_audio_probe=1 reads only DEVID/REVID over existing bitbang I2C;
default performs no amp transfers. Does not enable/reset/power the CS35L43.
"""
import hashlib
import json
from pathlib import Path
import sys

INCLUDE = 'haotian_cs35l43.inc'


def transform_amp(text):
    assert INCLUDE not in text, 'haotian audio overlay already applied'
    anchor = '\nbool\nannibale_i2c_xfer('
    assert text.count(anchor) == 1, 'unexpected amplifier transport source'
    marker = '#define say(...) printf("damp: " __VA_ARGS__)\n'
    assert text.count(marker) == 1, 'unexpected amplifier logging source'
    text = text.replace(marker, marker +
        '\n/* Haotian must never use the K90 amp initialization fallback. */\n'
        'static bool haotian_legacy_audio_blocked = true;\n', 1)
    guards = [
        ('annibale_audio_amp_set_volume(uint32_t below_eighths_db, bool muted)\n{\n', '\tif (haotian_legacy_audio_blocked) { return; }\n'),
        ('annibale_audio_amp_probe(void)\n{\n', '\tif (haotian_legacy_audio_blocked) { return false; }\n'),
        ('annibale_audio_amp_power(bool on)\n{\n', '\tif (haotian_legacy_audio_blocked) { return false; }\n'),
        ('annibale_audio_amp_status(const char *when)\n{\n', '\tif (haotian_legacy_audio_blocked) {\n\t\tprintf("haudio: legacy amp status blocked (%s)\\n", when);\n\t\treturn;\n\t}\n'),
    ]
    for entry, guard in guards:
        assert text.count(entry) == 1, 'unexpected legacy amplifier entry point'
        text = text.replace(entry, entry + guard, 1)
    return text.rstrip() + '\n\n#include "' + INCLUDE + '"\n'


def transform_reach(text):
    assert 'annibale_audio_haotian_init' not in text, 'haotian audio overlay already applied'
    anchor = '\tuint32_t speaker = 1;\n'
    assert text.count(anchor) == 1, 'unexpected AudioReach entry point'
    return text.replace(anchor, anchor +
        '\n\t/* Haotian has CS35L43, not the K90 TFA986x speaker chain. */\n'
        '\textern bool annibale_audio_haotian_init(void);\n'
        '\tif (annibale_audio_haotian_init()) { return; }\n', 1)


def main():
    root = Path(sys.argv[1]).resolve()
    content = Path(__file__).with_name(INCLUDE).read_text(encoding='utf-8')
    trees = [root/'xnu/files', root/'xnu-src/xnu-12377.121.6']
    changes = []
    for tree in trees:
        directory = tree/'bsd/dev/annibale'
        for name, transform in [('annibale_audio_amp.c', transform_amp),
                                ('annibale_audio_reach.c', transform_reach)]:
            path = directory/name
            before = path.read_text(encoding='utf-8')
            changes.append((path, before, transform(before)))
        assert not (directory/INCLUDE).exists(), 'include already present'
    for path, before, after in changes:
        path.write_text(after, encoding='utf-8')
        print(json.dumps({'path': str(path),
                          'before_sha256': hashlib.sha256(before.encode()).hexdigest(),
                          'after_sha256': hashlib.sha256(after.encode()).hexdigest()}))
    for tree in trees:
        (tree/'bsd/dev/annibale'/INCLUDE).write_text(content, encoding='utf-8')


if __name__ == '__main__':
    main()
