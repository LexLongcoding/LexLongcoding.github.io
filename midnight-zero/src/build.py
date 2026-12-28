"""Puts the page together: fonts, factory sounds, LCD letters, worklet and engine go into one index.html."""
import base64, json, pathlib, re, subprocess, sys
repo, out = map(pathlib.Path, sys.argv[1:3]); here = pathlib.Path(__file__).parent
b64 = lambda p: base64.b64encode(p.read_bytes()).decode()
def font(name):
    f = out / (name + ".woff2")
    subprocess.run([sys.executable, "-m", "fontTools.subset", str(repo / "Resources/Fonts" / (name + ".ttf")), "--unicodes=U+0020-007E,U+00A9,U+00B7,U+2013,U+2019",
                    "--flavor=woff2", "--layout-features=kern,liga", "--output-file=" + str(f)], check=True)
    return b64(f)
dots = {eval(c): [int(x) for x in row.split(",")] for c, row in re.findall(r"\{ ('(?:\\'|[^'])'), \{ ([\d, ]+) \} \}", (repo / "Source/UI/Theme.cpp").read_text(encoding="utf-8"))}
assert len(dots) > 40
meta = json.dumps(json.loads((out / "meta.json").read_text()), separators=(",", ":")).replace("</", "<\\/")
parts = {"FONT_LOGO": font("Michroma-Regular"), "FONT_MEDIUM": font("BarlowSemiCondensed-Medium"), "FONT_BOLD": font("BarlowSemiCondensed-SemiBold"), "META": meta,
         "DOTS": json.dumps(dots, separators=(",", ":")), "WASM": b64(out / "engine.wasm"), "WORKLET": json.dumps((here / "worklet.js").read_text()).replace("</", "<\\/"),
         "VERSION": (repo / "VERSION").read_text().strip()}
page = re.sub(r"\{\{(\w+)\}\}", lambda m: parts[m[1]], (here / "page.html").read_text(encoding="utf-8"))
(here.parent / "index.html").write_text(page, encoding="utf-8"); print(f"index.html: {len(page) / 1024:.0f} KB")
