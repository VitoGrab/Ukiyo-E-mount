#!/usr/bin/env bash
set -euo pipefail

PROJECT="/root/projects/Ukiyo-E-mount"
OUT="/tmp/ukiyo-release"
PIO="/opt/platformio/bin/pio"

cd "$PROJECT"

VERSION=$(python3 -c 'import json; print(json.load(open("config/protocol_identity.json"))["project_version"])')
TAG="v${VERSION}"

# Verify release and source revision
gh release view "$TAG" >/dev/null
git fetch origin tag "$TAG"

if [[ "$(git rev-parse HEAD)" != "$(git rev-parse "${TAG}^{commit}")" ]]; then
    echo "ERROR: HEAD does not match release tag $TAG"
    exit 1
fi

if ! git diff --quiet HEAD --; then
    echo "ERROR: Working tree contains modified tracked files"
    exit 1
fi

# Clean output directory
rm -rf -- "$OUT"
mkdir -p "$OUT"

# Prepare lens profiles
python3 tools/prepare_lens_profiles.py --verify-only

# Build both firmware variants
"$PIO" run -e seeed_xiao
"$PIO" run -e seeed_xiao_production

# Copy firmware binaries
cp .pio/build/seeed_xiao/firmware.bin \
    "$OUT/Ukiyo-${TAG}-debug.bin"

cp .pio/build/seeed_xiao_production/firmware.bin \
    "$OUT/Ukiyo-${TAG}-production.bin"

# Package supported lens profiles
python3 - "$OUT/Ukiyo-${TAG}-lens-profiles.zip" <<'PY'
import json
import sys
from zipfile import ZipFile, ZIP_DEFLATED

with open("profiles/profiles.json") as f:
    catalog = json.load(f)

with ZipFile(sys.argv[1], "w", ZIP_DEFLATED) as archive:
    for profile in catalog:
        archive.write(f"profiles/{profile['profile_id']}.bin")

    archive.write("profiles/profiles.json")
    archive.write("profiles/focal_length_maps.json")
    archive.write("profiles/README.md")
PY

# Generate checksums
cd "$OUT"
sha256sum *.bin *.zip > SHA256SUMS.txt

# Upload release assets
cd "$PROJECT"
gh release upload "$TAG" "$OUT"/* --clobber

echo "RELEASE_ASSETS=SUCCESS"
ls -lh "$OUT"