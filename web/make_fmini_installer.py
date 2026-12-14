#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build the Fmini-1 Pro launch page with its FM-1 installer and firmware embedded.

  web/make_fmini_installer.py build/fmini-1-pro-fm1-<version>.fwsc OUT.html [VERSION]

Serve over HTTPS or http://localhost in a browser with Web MIDI and SysEx support.
"""
import base64
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from make_site import HERE, strip_module, product_of  # noqa: E402


def package(path, version):
    path = Path(path)
    raw = path.read_bytes()
    product = product_of(raw)
    if product != "Fmini1Pro-FM1_900" or b"FELUCCA-LOADER-1" not in raw:
        raise SystemExit(f"{path}: not an FM-1 Pro package with a Felucca loader (identity {product!r})")
    return {"product": product, "label": "FM-1", "file": path.name, "version": version,
            "pkg": "data:application/octet-stream;base64," + base64.b64encode(raw).decode()}


def main(pkg, out, version="1.0.0"):
    firmware = package(pkg, version)
    html = (HERE / "site_fmini.html").read_text(encoding="utf-8")
    lib = "\n".join(strip_module((HERE / f).read_text(encoding="utf-8")) for f in ("fm1pkg.js", "fm1ota.js", "fm1backup.js"))
    meta = json.dumps({"version": version, "pkgs": [firmware]})
    imgs = {p.stem: ("data:image/" + ("webp" if p.suffix == ".webp" else "png") + ";base64,") + base64.b64encode(p.read_bytes()).decode() for p in sorted((HERE.parent / "assets" / "site").glob("*.*"))}
    names = re.findall(r'"([A-Z0-9 .\'/+&-]{2,12})"', (HERE.parent / "firmware" / "src" / "eng_fmini_presets.h").read_text())[:10]
    html = html.replace("/*IMGS*/{}", json.dumps(imgs)).replace("/*PRESETS*/[]", json.dumps(names))
    for mark in ("/*LIB*/", "/*META*/"):
        if html.count(mark) != 1:
            raise SystemExit(f"site_fmini.html must contain {mark} once")
    html = html.replace("/*LIB*/", lib).replace("/*META*/", meta)
    Path(out).write_text(html, encoding="utf-8")
    print(f"{out}: {len(html)} B, {firmware['product']} v{version}")


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    main(*sys.argv[1:])
