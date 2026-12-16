#!/bin/sh
# Delete the unused bundles found by the 2026-12-09 audit. Run ON THE SERVER:
#
#   sh cleanup-assets.sh --dry-run     # as chs: shows what would happen
#   sudo sh cleanup-assets.sh          # deletes
#
# The list is fixed, NOT recomputed, so this deletes nothing the audit didn't
# list. Before each delete it re-checks that the site's CURRENT index.html
# doesn't reference the file. If a deploy has happened since the audit and
# brought a file back into use, it's skipped rather than broken.

set -eu

DRY=0
[ "${1:-}" = "--dry-run" ] && DRY=1

deleted=0; skipped=0; missing=0

clean() {
    site="$1"; shift
    dir="/var/www/$site/assets"
    index="/var/www/$site/index.html"
    [ -f "$index" ] || { echo "!! $index not found, skipping $site"; return; }
    for f in "$@"; do
        path="$dir/$f"
        if [ ! -e "$path" ]; then
            echo "   gone     $site/$f"; missing=$((missing + 1)); continue
        fi
        if grep -qF "$f" "$index"; then
            echo "!! IN USE  $site/$f (index.html references it) - skipped"
            skipped=$((skipped + 1)); continue
        fi
        if [ $DRY -eq 1 ]; then
            echo "   would delete $site/$f"
        else
            rm -f -- "$path"
            echo "   deleted  $site/$f"
        fi
        deleted=$((deleted + 1))
    done
}

clean usbknob \
    index-5OzrRtdS.js index-BRfiMMmp.js index-BUptZyNJ.js index-BneAaSfx.js \
    index-BsxQ1_s2.js index-BzIOo-OP.js index-CGiGFaIw.js index-D1OZN820.js \
    index-D4KmCc84.js index-DdxnUIZA.js index-c0aN2MCF.js index-m2lcggAy.js \
    index-6Zg6Dgps.css index-BXs02xLO.css index-Dtqps-mN.css index-PhAhgvQG.css

clean midiknob \
    index-BsxQ1_s2.js index-DdxnUIZA.js index-No4SjLwO.js \
    index-CU1fGRh2.css index-Dtqps-mN.css

clean midiadapter \
    index-BsxQ1_s2.js index-DdxnUIZA.js index-Dtqps-mN.css

clean tinyvolumeknob \
    index-BsxQ1_s2.js index-DdxnUIZA.js index-Dtqps-mN.css

clean makethewords \
    index-B6GODa5A.js index-BIdcdd47.js index-Bbq15_sN.js index-CAzV5Dd5.js \
    index-CTDwWH3M.js index-CeF23dQr.js index-jfMKzt-f.js

echo
if [ $DRY -eq 1 ]; then
    echo "dry run: $deleted would be deleted, $skipped in use (skipped), $missing already gone"
else
    echo "$deleted deleted, $skipped in use (skipped), $missing already gone"
fi
