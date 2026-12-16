#!/bin/sh
# Install a staged dist-sites/<domain>/ build into its live web root.
# Run ON THE SERVER, with sudo, from the staging directory:
#
#   sudo sh install-site.sh /var/www/midiknob
#
# Order matters. Assets have content-hashed names and are only ever ADDED, so
# a browser holding the old index.html can still load the old bundle. The new
# index.html goes in LAST, by rename, so no request ever sees a half-written
# page or a page pointing at files that aren't there yet.
#
# Rollback: sudo cp -a <backup>/index.html <webroot>/index.html
# (the old assets are still there, so that's all it takes).

set -eu

WEBROOT="${1:?usage: sudo sh install-site.sh /var/www/<site>}"
STAGE="$(cd "$(dirname "$0")" && pwd)"
STAMP="$(date +%Y%m%d-%H%M%S)"
BACKUP="${WEBROOT}.bak-${STAMP}"

[ -d "$WEBROOT" ] || { echo "no such web root: $WEBROOT"; exit 1; }
[ -f "$STAGE/index.html" ] || { echo "no index.html in $STAGE"; exit 1; }

echo "checking staged files against SHA256SUMS..."
(cd "$STAGE" && sha256sum -c --quiet SHA256SUMS)

echo "checking every file the new index.html references is staged..."
for ref in $(grep -o '/assets/[^"]*' "$STAGE/index.html"); do
    [ -f "$STAGE$ref" ] || { echo "MISSING: $ref"; exit 1; }
done

echo "backing up $WEBROOT -> $BACKUP"
cp -a "$WEBROOT" "$BACKUP"

echo "adding assets (nothing is deleted)..."
mkdir -p "$WEBROOT/assets"
cp "$STAGE"/assets/* "$WEBROOT/assets/"
cp "$STAGE/favicon.ico" "$WEBROOT/favicon.ico"
chown -R root:root "$WEBROOT/assets" "$WEBROOT/favicon.ico"
chmod 644 "$WEBROOT"/assets/* "$WEBROOT/favicon.ico"

echo "swapping index.html..."
cp "$STAGE/index.html" "$WEBROOT/.index.html.new"
chown root:root "$WEBROOT/.index.html.new"
chmod 644 "$WEBROOT/.index.html.new"
mv -f "$WEBROOT/.index.html.new" "$WEBROOT/index.html"

echo
echo "done. live index.html now references:"
grep -o '/assets/[^"]*' "$WEBROOT/index.html"
echo
echo "rollback: sudo cp -a $BACKUP/index.html $WEBROOT/index.html"
