#!/bin/sh
# Seitenzahl zu Treffern: seitevon.sh <txt> <muster>
awk -v pat="$2" '/^===== Seite/ {s=$3} tolower($0) ~ tolower(pat) {print "S." s ": " $0}' "$1" | head -${3:-8}
