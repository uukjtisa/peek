"""Fails when a colour is written anywhere but src/ui/theme.cpp. `--selftest` proves it can fail."""
import re, sys
from pathlib import Path
BAD = re.compile(r"\bRGB\(\s*\d|ColorF\(\s*(0x|\d|D2D1)|\b0x[0-9a-fA-F]{6}\b(?!\w)|\(COLORREF\)\s*\d")
def bad(text): return [n for n, l in enumerate(text.splitlines(), 1) if BAD.search(l) and "STANDARD OK:" not in l]
if "--selftest" in sys.argv:
    assert bad("x = RGB(1,2,3);") and bad("D2D1::ColorF(0xff00ff)") and bad("c(0x123456)") and not bad("icon(0xE8BB)") and not bad("f(theme().bar)")
    print("selftest passed"); sys.exit()
root = Path(__file__).parent.parent / "src"
hits = [f"{f.relative_to(root.parent)}:{n}" for f in root.rglob("*") if f.suffix in (".cpp", ".h") and f.name != "theme.cpp" for n in bad(f.read_text("utf-8"))]
print("\n".join(hits) or "colours: clean"); sys.exit(bool(hits))
