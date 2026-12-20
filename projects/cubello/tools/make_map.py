"""Write MAP.txt (function starts for the translator) from the decomp's symbols.txt."""
import re, sys
from pathlib import Path
root = Path(__file__).resolve().parents[3]
sym = Path(sys.argv[1]) if len(sys.argv) > 1 else root.parent / "decomp/config/WPRE/symbols.txt"
out = {}
for l in sym.read_text().splitlines():
    m = re.match(r'(".*?"|\S+) = (\.?\w+):0x(\w+);.*type:function', l)
    if m:
        out.setdefault(int(m[3], 16), m[1].strip('"'))
text = sym.read_text()
# The translator knows CodeWarrior's register save/restore helpers by their _save_gpr_N names.
for kind in ("savegpr", "restgpr", "savefpr", "restfpr"):
    first = int(re.search(rf"_{kind}_14 = \.text:0x(\w+);", text)[1], 16)
    for n in range(14, 32):
        out[first + 4 * (n - 14)] = f"_{kind[:4]}_{kind[4:]}_{n}"
# Catch blocks (make_catches.py) are entries of their own.
for l in (root / "projects/cubello/CATCHES.txt").read_text().splitlines():
    landing = int(l.split()[2], 16)
    out[landing] = f"catch_{landing:08X}"
(root / "projects/cubello/MAP.txt").write_text("".join(f"{a:08x} {n}\n" for a, n in sorted(out.items())))
print(len(out), "functions")
