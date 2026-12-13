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

with tempfile.TemporaryDirectory() as folder:
    root = Path(folder)
    subprocess.run([tool], cwd=root, check=True)
    sheet = root / 'SHEET.ANI'
    header = root / 'SHEET.H'
    data, generated = sheet.read_bytes(), header.read_bytes()
    assert len(data) == 4*266
    rows = header.read_text().split('sheet[4][16][16] = {')[1].split('};')[0]
    indices = bytes(map(int, re.findall(r'\d+', rows)))
    assert indices == bytes((i+f)%16 for f in range(4) for i in range(256))
    for f in range(4):
        record = data[f*266:(f+1)*266]
        assert record[:8] == b'DPSP\x01\x10\x10\0'
        assert record[8:264] == indices[f*256:(f+1)*256]
        bad = bytearray(data)
        bad[f*266+8] ^= 1
        sheet.write_bytes(bad)
        assert subprocess.run([tool,'sheet'],cwd=root).returncode
        assert header.read_bytes() == generated
    sheet.write_bytes(data)
    header.write_bytes(generated+b'/* mine */')
    assert subprocess.run([tool,'sheet'],cwd=root).returncode
    assert header.read_bytes() == generated+b'/* mine */'
    print('Four frame round trip, 1024 indices and file protection passed')
