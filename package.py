"""Build a local DOSDev package with the manual and rebuildable source."""
import gzip
import hashlib
import io
from pathlib import Path
import tarfile

sources = (
    "MAIN.C", "DOC.C", "DOC.H", "FORMATS.C", "FORMATS.H", "ART.C", "ART.H",
    "TKG.C", "TKG.H", "TKGDOS.C", "TK.H", "TKLICENS.TXT", "LICENSE",
    "DL.C", "DL.H", "DLTKG.C", "DLTKG.H", "DLLICENS.TXT",
    "BUILD.BAT", "Makefile", "project.ini", "README.md", "module.ini", "package.py",
    "tests/check.py", "tests/FILES.C", "tests/DOCTEST.C", "tests/UITEST.C",
    "tests/TKGHOST.C", "tests/TKGHOST.H",
)


def make_package():
    exe = Path("DP.EXE").read_bytes()
    if not exe.startswith(b"MZ") or len(exe) < 20000:
        raise ValueError("Expected DP.EXE built with DJGPP")
    files = {
        "module.ini": Path("module.ini").read_bytes(),
        "drive-e/BIN/DP.EXE": exe,
        "docs/DP/LICENSE": Path("LICENSE").read_bytes(),
        "docs/DP/README.md": Path("README.md").read_bytes(),
    }
    for name in sources:
        files["docs/sources/DP/" + name] = Path(name).read_bytes()
    sums = "".join(f"{hashlib.sha256(data).hexdigest()}  {name}\n"
                   for name, data in sorted(files.items()))
    ordered = {"module.ini": files.pop("module.ini"),
               "package.sha256": sums.encode(), **files}
    out = Path("build/dp.ddev")
    out.parent.mkdir(exist_ok=True)
    temp = out.with_suffix(".part")
    with temp.open("wb") as raw, gzip.GzipFile(filename="", fileobj=raw, mode="wb", mtime=0) as compressed:
        with tarfile.open(fileobj=compressed, mode="w", format=tarfile.USTAR_FORMAT) as tar:
            for name, data in ordered.items():
                entry = tarfile.TarInfo("dp/" + name)
                entry.size = len(data)
                tar.addfile(entry, io.BytesIO(data))
    temp.replace(out)
    print(out)


if __name__ == "__main__":
    make_package()
