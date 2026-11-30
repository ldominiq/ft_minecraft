#!/usr/bin/env bash
# Copies the website into the nginx folder.
# Run from the repository root:   sudo ./deploy/install-web.sh
set -euo pipefail

DEST="${1:-/var/www/ft_minecraft}"

mkdir -p "$DEST/screenshots"
cp web/index.html                      "$DEST/"
cp assets/textures/FT-MINECRAFT.png    "$DEST/logo.png"
cp assets/textures/icon.png            "$DEST/icon.png"
cp fonts/upheavtt.ttf                  "$DEST/upheavtt.ttf"
cp assets/screenshots/*.png            "$DEST/screenshots/"

echo "Website installed in $DEST"
