#!/usr/bin/env bash
set -euo pipefail

REPOSITORY="Reaccionador2Jeje/CelestieMAN-PS3"
CURRENT_VERSION="${1:-0.0.0}"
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

mapfile -t UPDATE_INFO < <(python3 - "$TMP_DIR/release.json" "$CURRENT_VERSION" <<'PY')
import json, re, sys
data=json.load(open(sys.argv[1], encoding="utf-8"))
current=sys.argv[2].lstrip("v")
tag=data.get("tag_name","").lstrip("v")
def parts(value):
    match=re.match(r"^(\d+)\.(\d+)\.(\d+)(?:[-+].*)?$", value)
    if not match:
        raise SystemExit("Unsupported version format: "+value)
    return tuple(map(int,match.groups()))
if parts(tag) <= parts(current):
    print("UP_TO_DATE")
    raise SystemExit(0)
assets={a["name"]:a["browser_download_url"] for a in data.get("assets",[])}
archive=next((n for n in assets if n.startswith("celestieman-linux-x86_64-"+data["tag_name"]) and n.endswith(".tar.gz")),None)
checksum=archive+".sha256" if archive else None
if not archive or checksum not in assets:
    raise SystemExit("Latest release has no Linux development archive/checksum.")
print(tag)
print(assets[archive])
print(assets[checksum])
print(data.get("html_url",""))
PY
if [[ "${UPDATE_INFO[0]:-}" == "UP_TO_DATE" ]]; then
  echo "CelestieMan MOD is up to date ($CURRENT_VERSION)."
  exit 0
fi
if [[ "${#UPDATE_INFO[@]}" -lt 4 ]]; then
  echo "Could not read release information." >&2
  exit 1
fi
VERSION="${UPDATE_INFO[0]}"
ARCHIVE_URL="${UPDATE_INFO[1]}"
CHECKSUM_URL="${UPDATE_INFO[2]}"
RELEASE_URL="${UPDATE_INFO[3]}"
echo "Update available: $VERSION"
OUTPUT="$PWD/celestieman-update-$VERSION.tar.gz"
curl --fail --location --silent --show-error "$ARCHIVE_URL" -o "$OUTPUT"
curl --fail --location --silent --show-error "$CHECKSUM_URL" -o "$TMP_DIR/update.sha256"
EXPECTED="$(awk '{print $1}' "$TMP_DIR/update.sha256")"
ACTUAL="$(sha256sum "$OUTPUT" | awk '{print $1}')"
[[ "$EXPECTED" == "$ACTUAL" ]] || { rm -f "$OUTPUT"; echo "Checksum mismatch; update rejected." >&2; exit 1; }

echo "Verified update $VERSION downloaded."
echo "Release notes: $RELEASE_URL"
echo "Archive: $OUTPUT"
echo "This script does not overwrite installed files. Extract and review the archive manually."
tar -tzf "$OUTPUT"
