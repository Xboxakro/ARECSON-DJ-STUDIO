#!/bin/sh
set -eu
DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
if command -v xdg-open >/dev/null 2>&1; then xdg-open "$DIR/index.html"
elif command -v firefox >/dev/null 2>&1; then firefox "$DIR/index.html"
else printf '%s\n' "Abre con Firefox o Chromium: $DIR/index.html"; fi
