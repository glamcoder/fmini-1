#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
version=$(sed -n 's/^#define FMINI_VERSION "v\(.*\)"/\1/p' firmware/src/core.h)
out=${1:-build/site-preview}
stem="fmini-1-pro"
mkdir -p "$out/editor" "$out/licenses/third-party" "$out/source" "$out/emulator-saves"
python3 web/make_fmini_installer.py "build/$stem-fm1-$version.fwsc" "$out/index.html" "$version"
cp "build/$stem-fm1-$version.fwsc" "build/$stem-smk37-$version.fwsc" \
   "build/$stem-smk37-elite-$version.fwsc" "build/$stem-smk37-mke-$version.fwsc" "$out/"
cp "build/$stem-fm1-$version.fwsc" "$out/$stem-$version.fwsc"
cp docs/favicon.png docs/pro-social.png "$out/"
cp web/editor_fmini.html "$out/editor/index.html"
cp web/emulator_saves.html "$out/emulator-saves/index.html"
cp -R docs/emu docs/manual docs/sounds "$out/"
cp LICENSE LICENSING.md CREDITS.md "$out/licenses/"
cp LICENSES/*.txt "$out/licenses/third-party/"
cat > "$out/licenses/index.html" <<'HTML'
<!doctype html><meta charset="utf-8"><title>Fmini-1 Pro licence notices</title>
<h1>Fmini-1 Pro licence notices</h1>
<ul><li><a href="LICENSE">GPL-3.0-only</a></li><li><a href="LICENSING.md">Licensing</a></li><li><a href="CREDITS.md">Credits</a></li></ul>
<h2>Third-party notices</h2><ul>
HTML
for notice in "$out"/licenses/third-party/*.txt; do
    name=${notice##*/}
    printf '<li><a href="third-party/%s">%s</a></li>\n' "$name" "$name" >> "$out/licenses/index.html"
done
printf '</ul>\n' >> "$out/licenses/index.html"
archive="$stem-$version-source.tar.gz"
git ls-files --recurse-submodules -z | tar --null -T - -czf "$out/source/$archive"
printf '<!doctype html><meta charset="utf-8"><title>Fmini-1 Pro source</title><p><a href="%s">Download the corresponding source for Fmini-1 Pro %s</a></p>\n' "$archive" "$version" > "$out/source/index.html"
(cd "$out" && if command -v sha256sum >/dev/null 2>&1; then
    sha256sum ./*.fwsc "source/$archive" > SHA256SUMS
else
    shasum -a 256 ./*.fwsc "source/$archive" > SHA256SUMS
fi)
