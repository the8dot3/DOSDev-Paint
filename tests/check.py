from pathlib import Path
import tempfile, subprocess, re
tool = Path('build/files').resolve()
with tempfile.TemporaryDirectory() as folder:
    root = Path(folder)
    subprocess.run([tool], cwd=root, check=True)
    art = root / 'HERO.SPR'
    header = root / 'HERO.H'
    data = art.read_bytes()
    assert data[:8] == b'DPSP\x01\x10\x10\0'
    assert data[8:264] == bytes(range(16))*16
    def pixels():
        rows = header.read_text().split('hero[16][16] = {')[1].split('};')[0]
        return bytes(map(int, re.findall(r'\d+', rows)))
    assert pixels() == data[8:264]
    original = header.read_bytes()
    # Corrupted data and hand edits must never be replaced.
    for bad in (data[:-1], data+b'x', data[:30]+b'\x08'+data[31:]):
        art.write_bytes(bad)
        assert subprocess.run([tool,'export'],cwd=root,stderr=subprocess.DEVNULL).returncode
        assert header.read_bytes()==original
    art.write_bytes(data)
    header.write_bytes(original+b'/* mine */')
    assert subprocess.run([tool,'export'],cwd=root,stderr=subprocess.DEVNULL).returncode
    assert header.read_bytes()==original+b'/* mine */'
print("Round trip, 256 exported indices, collisions, corruption and hand edits passed")
