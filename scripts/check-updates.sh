#!/usr/bin/env bash
set -euo pipefail

REPOSITORY="Reaccionador2Jeje/CelestieMAN-PS3"
CURRENT_VERSION="\${1:-0.0.0}"
API_URL="https://api.github.com/repos/$REPOSITORY/releases/latest"
TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT

for tool in curl python3 sha256sum tar; do
  command -v "$tool" >/dev/null 2>&1 || {
    echo "Missing required command: $tool" >&2
    exit 2
  }
done

echo "Checking CelestieMan MOD updates..."
curl --fail --location --silent --show-error "$API_URL" -o "$TMP_DIR/release.json"

python3 - "$TMP_DIR/release.json" "$CURRENT_VERSION" "$TMP_DIR/assets.env" <<'PY'
import json, re, sys
data=json.load(open(sys.argv[1], encoding="utf-8"))
current=sys.argv[2].lstrip("v")
out=sys.argv[3]
tag=data.get("tag_name","").lstrip("v")
def parts(value):
    match=re.match(r"^(\d+)\.(\d+)\.(\d+)(?:[-+].*)?$", value)
    if not match:
        raise SystemExit("Unsupported version format: "+value)
    return tuple(map(int,match.groups()))
if parts(tag) <= parts(current):
    print("CelestieMan MOD is up to date ("+current+").")
    raise SystemExit(10)
assets={a["name"]:a["browser_download_url"] for a in data.get("assets",[])}
archive=next((n for n in assets if n.startswith("celestieman-linux-x86_64-"+data["tag_name"]) and n.endswith(".tar.gz")),None)
checksum=archive+".sha256" if archive else None
if not archive or checksum not in assets:
    raise SystemExit("Latest release has no Linux development archive/checksum.")
with open(out,"w",encoding="utf-8") as f:
    f.write("VERSION="+tag+"\n")
    f.write("ARCHIVE_URL="+assets[archive]+"\n")
    f.write("CHECKSUM_URL="+assets[checksum]+"\n")
    f.write("RELEASE_URL="+data.get("html_url","")+"\n")
print("Update available: "+tag)
PY
status=$?
if [[ "$status" -eq 10 ]]; then exit 0; fi
if [[ "$status" -ne 0 ]]; then exit "$status"; fi

# shellcheck disable=SC1090
source "$TMP_DIR/assets.env"
curl --fail --location --silent --show-error "$ARCHIVE_URL" -o "$TMP_DIR/update.tar.gz"
curl --fail --location --silent --show-error "$CHECKSUM_URL" -o "$TMP_DIR/update.sha256"
EXPECTED="$(awk '{print $1}' "$TMP_DIR/update.sha256")"
ACTUAL="$(sha256sum "$TMP_DIR/update.tar.gz" | awk '{print $1}')"
[[ "$EXPECTED" == "$ACTUAL" ]] || { echo "Checksum mismatch; update rejected." >&2; exit 1; }

echo "Verified update $VERSION downloaded."
echo "Release notes: $RELEASE_URL"
echo "Archive: $TMP_DIR/update.tar.gz"
echo "This script does not overwrite installed files. Extract and review the archive manually."
tar -tzf "$TMP_DIR/update.tar.gz"
