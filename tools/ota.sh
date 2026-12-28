#!/usr/bin/env bash
# Builds the firmware, installs it on the car over Wi-Fi and waits until the new version answers.
#
#   tools/ota.sh                    (http://minicar.local)
#   tools/ota.sh 192.168.178.20     (another address)
#
# Needs ESP-IDF in the environment: source ~/.espressif/tools/activate_idf_v6.1.sh
set -euo pipefail

die() { echo "error: $*" >&2; exit 1; }

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CAR="http://${1:-minicar.local}"
BIN="$ROOT/build/freenove_4wd_esp32.bin"
ELF="$ROOT/build/freenove_4wd_esp32.elf"
WAIT_S=60

command -v idf.py >/dev/null || die "idf.py not found: source ESP-IDF first"
curl -sf -m 5 -o /dev/null "$CAR/api/status" || die "no answer from $CAR"

echo "== Building"
idf.py -C "$ROOT" build

# The first 8 hex digits of the .elf file's SHA-256, as in the car's /api/system
BUILD_ID="$(shasum -a 256 "$ELF" | cut -c1-8)"

echo "== Installing build $BUILD_ID on $CAR"
ANSWER="$(mktemp)"
trap 'rm -f "$ANSWER"' EXIT
STATUS="$(curl --progress-bar --connect-timeout 5 -m 180 -o "$ANSWER" -w '%{http_code}' \
    -H 'Content-Type: application/octet-stream' --data-binary "@$BIN" "$CAR/api/firmware")" \
    || die "upload failed; the car keeps its current version. $(cat "$ANSWER")"
[ "$STATUS" = 200 ] || die "the car refused it: $(cat "$ANSWER")"

echo "== Waiting for the new version"
for ((end = SECONDS + WAIT_S; SECONDS < end; )); do
    sleep 1
    # Reading the status is also what makes the car keep the new version
    if curl -sf -m 2 "$CAR/api/system" | grep -q "\"build_id\":\"$BUILD_ID\"" &&
        curl -sf -m 2 "$CAR/api/status" | grep -q '"confirmed":true'; then
        echo "== Done: the car runs build $BUILD_ID"
        exit 0
    fi
done
die "build $BUILD_ID doesn't answer. The car returns to the previous version within 5 minutes; check the System tab"
