"""CLI streams, Unicode paths, overwrite policy and failure behavior."""
import pathlib
import subprocess
import sys
import tempfile

exe = str(pathlib.Path(sys.argv[1]).resolve())
def run(*args, data=None, code=0):
    p = subprocess.run([exe, *map(str, args)], input=data, capture_output=True)
    assert p.returncode == code, (args, p.returncode, p.stderr)
    return p.stdout

run('--help')
run('--version')
run('unknown', code=2)
binary = run('pack', '-', '-', data=b'<NeoX item="001"><Child>text</Child></NeoX>')
assert binary[:4] == bytes.fromhex('c159410d')
xml = run('unpack', '-', '-', data=binary)
assert b'item="001"' in xml and b'nxb:version="1"' in xml
assert run('pack', '-', '-', data=xml) == binary
assert b'nxb:' not in run('unpack', '-', '-', '--plain', data=binary)
run('pack', '-', '-', '--plain', data=b'<R/>', code=2)
run('pack', '-', '-', data=b'<broken>', code=1)
with tempfile.TemporaryDirectory(prefix='nxbxml-') as name:
    root = pathlib.Path(name)
    source = root / 'input 魔法.xml'
    output = root / 'output 魔法.bxml'
    source.write_bytes(b'<R name="source"/>')
    run('pack', source, output)
    original = output.read_bytes()
    run('pack', source, output, code=1)
    assert output.read_bytes() == original
    run('pack', source, source, '--force', code=1)
    assert source.read_bytes() == b'<R name="source"/>'
    source.write_bytes(b'<R name="changed"/>')
    run('pack', source, output, '--force')
    assert output.read_bytes() != original
    unchanged = output.read_bytes()
    source.write_bytes(b'<broken>')
    run('pack', source, output, '--force', code=1)
    assert output.read_bytes() == unchanged
print('CLI checks passed')
