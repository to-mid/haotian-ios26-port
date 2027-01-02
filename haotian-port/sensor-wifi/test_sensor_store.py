import subprocess
import sys
import tempfile
from pathlib import Path

here = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    source = root / 'source'
    source.mkdir()
    runner = root / 'test.c'
    runner.write_text('''#define SENSOR_STORE_TEST
#include "sensor_store.c"
int main(int argc, char **argv) { return argc == 3 ? publish(argv[1], argv[2]) : 99; }
''')
    binary = root / 'test'
    subprocess.run(['clang', '-Wall', '-Werror', '-I', here, runner, '-o', binary], check=True)
    def run(folder, filesystem='ramfs'):
        return subprocess.run([binary, folder, filesystem], cwd=root).returncode
    target = root / 'annibale'
    assert run(source, 'apfs') == 1 and not list(root.glob('.haotian-*'))
    assert run(source) == 3 and not target.exists()
    if len(sys.argv) > 1:
        source = Path(sys.argv[1]).resolve()
    else:
        for name in ['vendor/etc/sensors/sns_reg_config', 'odm/etc/sensors/config/sm8750_default_sensors.json',
                     'odm/etc/sensors/config/sm8750_lsm6dsv_0.json', 'persist/sensors/registry/parsed_file_list.csv',
                     'persist/sensors/registry/registry/sm8750_default_sensors.json.default_sensors.accel']:
            path = source / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b'fixture')
    result = run(source)
    assert result == 0, (result, list(root.glob('.haotian-*/*'))[:5])
    paths = [path for path in source.rglob('*') if path.is_file()]
    for path in paths:
        assert (target / path.relative_to(source)).read_bytes() == path.read_bytes()
    (target / 'keep').touch()
    assert run(source) == 4 and (target / 'keep').exists()
    print('PASS: RAM-only sensor store, no overwrite, verified files:', len(paths))
