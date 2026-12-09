#!/usr/bin/env bash
# Lambda1VR Teleport Comfort Version (unofficial) - VisCulture, 2026. GPLv3, see LICENSE.
#
# Fetches the runtime assets that Lambda1VR keeps out of git: the VR hand and
# weapon models, sounds and menu backgrounds. It downloads the official
# Lambda1VR v1.7.4 release APK from Team Beef Studios' GitHub releases, checks
# its SHA-256, and copies the APK's assets/ folder into this repository's
# assets/ folder. Files already in the repository are never overwritten.
#
# These files are not part of this repository and are not redistributed by it.
# They belong to their respective authors (see https://www.lambda1vr.com/credits.html).
#
# Usage: scripts/fetch-official-assets.sh
# Needs: curl, unzip, and sha256sum or shasum.

set -euo pipefail

APK_URL="https://github.com/Team-Beef-Studios/Lambda1VR/releases/download/v1.7.4/lambda1vr-v1.7.4.apk"
APK_SHA256="23e0d2ecb230ca49a4e23bead213735c3ac6097cf46aa741fac76b184adece48"

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

for tool in curl unzip; do
    command -v "$tool" >/dev/null || { echo "error: $tool is not installed" >&2; exit 1; }
done
if command -v sha256sum >/dev/null; then
    sha256() { sha256sum "$1" | cut -d' ' -f1; }
elif command -v shasum >/dev/null; then
    sha256() { shasum -a 256 "$1" | cut -d' ' -f1; }
else
    echo "error: sha256sum or shasum is needed" >&2; exit 1
fi

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

echo "Downloading the official Lambda1VR v1.7.4 APK..."
curl -fL --progress-bar -o "$TMP/lambda1vr.apk" "$APK_URL"

actual="$(sha256 "$TMP/lambda1vr.apk")"
if [ "$actual" != "$APK_SHA256" ]; then
    echo "error: checksum mismatch (expected $APK_SHA256, got $actual)" >&2
    exit 1
fi

echo "Copying assets into $ROOT/assets (existing files are kept)..."
before=$(find "$ROOT/assets" -type f | wc -l)
unzip -q -n "$TMP/lambda1vr.apk" 'assets/*' -d "$ROOT"
after=$(find "$ROOT/assets" -type f | wc -l)

echo "Done: $((after - before)) files added."
