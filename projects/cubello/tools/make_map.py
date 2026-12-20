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
(root / "projects/cubello/MAP.txt").write_text("".join(f"{a:08x} {n}\n" for a, n in sorted(out.items())))
print(len(out), "functions")
