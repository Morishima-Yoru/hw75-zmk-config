#!/usr/bin/env bash
# Build HW-75 Dynamic rev B firmware and publish a validated UF2 artifact.
# Usage: scripts/build-dynamic.sh [tag]   (run in WSL archlinux)
set -euo pipefail

repo_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
build_dir=${HW75_ZMK_BUILD_DIR:-$HOME/hw75-zmk-build}
venv=${HW75_ZMK_VENV:-$HOME/hw75-zmk-venv}
tag=${1:-$(git -C "$repo_dir" rev-parse --short HEAD)}
date=$(date +%F)

# The build workspace uses a copy of config/, so mirror it with --delete.
rsync -a --delete "$repo_dir/config/" "$build_dir/config/"

# shellcheck disable=SC1091
source "$venv/bin/activate"
cd "$build_dir"

# Keep the zmk checkout on the revision pinned in config/west.yml.
revision=$(awk '/revision:/ {print $2; exit}' "$repo_dir/config/west.yml")
pinned=$(git -C zmk rev-parse -q --verify "${revision}^{commit}" 2>/dev/null || true)
if [ "$pinned" != "$(git -C zmk rev-parse HEAD)" ]; then
	echo "Updating zmk to $revision" >&2
	west update zmk
fi

west build -d build-screen -s zmk/app -b hw75_dynamic@B -- \
	-DZMK_CONFIG="$build_dir/config" \
	-DKEYMAP_FILE="$build_dir/config/hw75_dynamic.keymap"

grep -q '^CACHED_BOARD:STRING=hw75_dynamic@B$' build-screen/CMakeCache.txt
grep -q '^CONFIG_BOARD_HW75_DYNAMIC=y$' build-screen/zephyr/.config
grep -q 'gate-line-width = < 0xa >' build-screen/zephyr/zephyr.dts

artifact_dir="$repo_dir/.artifact"
name="hw75_dynamic_B_${tag}_${date}"
mkdir -p "$artifact_dir"
cp build-screen/zephyr/zmk.uf2 "$artifact_dir/$name.uf2"
cp build-screen/zephyr/zmk.bin "$artifact_dir/$name.bin"

python3 - "$artifact_dir/$name.uf2" "$artifact_dir/$name.bin" <<'PY'
import struct
import sys

uf2_path, bin_path = sys.argv[1], sys.argv[2]
uf2 = open(uf2_path, "rb").read()
binary = open(bin_path, "rb").read()

if len(uf2) % 512 != 0:
    raise SystemExit("UF2 size is not a multiple of 512")

blocks = len(uf2) // 512
payload = bytearray()
for index in range(blocks):
    block = uf2[index * 512 : (index + 1) * 512]
    magic0, magic1, flags, addr, size, block_no, total, family = struct.unpack_from(
        "<8I", block
    )
    if (
        magic0 != 0x0A324655
        or magic1 != 0x9E5D5157
        or struct.unpack_from("<I", block, 508)[0] != 0x0AB16F30
    ):
        raise SystemExit(f"invalid UF2 magic in block {index}")
    if flags != 0x2000 or family != 0x57755A57:
        raise SystemExit(f"unexpected UF2 flags or family in block {index}")
    if block_no != index or total != blocks or size != 256:
        raise SystemExit(f"bad UF2 block numbering in block {index}")
    if addr != 0x8010000 + index * 256:
        raise SystemExit(f"unexpected UF2 target address in block {index}")
    payload += block[32 : 32 + size]

if bytes(payload[: len(binary)]) != binary:
    raise SystemExit("UF2 payload does not match the .bin")
if any(payload[len(binary) :]):
    raise SystemExit("UF2 padding is not zero")

print(f"UF2 OK: {blocks} blocks, start 0x8010000, bin {len(binary)} bytes")
PY

sha256sum "$artifact_dir/$name.uf2" "$artifact_dir/$name.bin"
