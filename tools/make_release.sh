#!/bin/sh
# UFO BOX release helper: run it in ~/barfbeat after a successful build.
#   sh tools/make_release.sh
# It collects the firmware package and a source zip in release/, then prints the GitHub commands.
set -e
cd "$(dirname "$0")/.."
PKG=build/barfbeat-1.0.fwsc
[ -f "$PKG" ] || { echo "no $PKG: run the build first (sh ./build.sh --release 1.0)"; exit 1; }
mkdir -p release
cp "$PKG" release/UFO-BOX-V1.fwsc
rm -f release/UFO-BOX-V1-source.zip
zip -q -r release/UFO-BOX-V1-source.zip . -x "build/*" "release/*" ".git/*" "*.o" "*.pyc"
( cd release && sha256sum UFO-BOX-V1.fwsc UFO-BOX-V1-source.zip > SHA256SUMS.txt )
ls -la release
echo
echo "Now, with the GitHub CLI (gh auth login once), from this folder:"
echo "  gh release create v1.0 release/UFO-BOX-V1.fwsc release/UFO-BOX-V1-source.zip release/SHA256SUMS.txt \\"
echo "     --title 'UFO BOX V1' --notes-file RELEASE-NOTES-V1.md"
echo "Or on github.com: Releases > Draft a new release > tag v1.0 > paste RELEASE-NOTES-V1.md > attach the three files."
