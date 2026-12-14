#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$SCRIPT_DIR"

export PATH="/usr/local/bin:/opt/homebrew/bin:$PATH"

# Prefer Kiri (uses Kiri Forge by default for `kiri build`), fallback to Docker.
if [[ -n "${CONTAINER_CLI:-}" ]]; then
  CLI="$CONTAINER_CLI"
elif command -v kiri >/dev/null 2>&1; then
  CLI="kiri"
elif command -v docker >/dev/null 2>&1; then
  CLI="docker"
else
  echo "Neither 'kiri' nor 'docker' was found in PATH."
  exit 1
fi

if ! "$CLI" info >/dev/null 2>&1; then
  if [[ "$CLI" == "kiri" ]]; then
    echo "Kiri engine is not responding. Try: kiri start (or kiri doctor)"
  else
    echo "Docker daemon is not running. Please start Docker Desktop first."
  fi
  exit 1
fi

case "$(uname -m)" in
  arm64|aarch64) DEFAULT_PLATFORM="linux/arm64" ;;
  x86_64|amd64)  DEFAULT_PLATFORM="linux/amd64" ;;
  *)             DEFAULT_PLATFORM="linux/$(uname -m)" ;;
esac

IMAGE_NAME="${IMAGE_NAME:-306kernels-redbull-kbuild:latest}"
PLATFORM="${PLATFORM:-$DEFAULT_PLATFORM}"
KERNEL_SRC="$(cd "$SCRIPT_DIR/.." && pwd)"
KERNEL_SHA="$(git -C "$KERNEL_SRC" rev-parse --short=7 HEAD 2>/dev/null || echo "local")"

mkdir -p out

echo "Building image ($IMAGE_NAME) with $CLI..."
"$CLI" build --platform "$PLATFORM" -t "$IMAGE_NAME" .

for vol in kbuild_src kbuild_out kbuild_stage kbuild_ccache; do
  "$CLI" volume create "$vol" >/dev/null
done

echo "Starting kernel build in container..."
"$CLI" run --rm --platform "$PLATFORM" \
  -e "KERNEL_LTO=${KERNEL_LTO:-thin}" \
  -e "LOCALVERSION=${LOCALVERSION:-}" \
  -e "KERNEL_SHA=${KERNEL_SHA}" \
  -e "USE_CCACHE=${USE_CCACHE:-1}" \
  -e "CLEAN=${CLEAN:-1}" \
  -v "$KERNEL_SRC:/host-src:ro" \
  -v "$SCRIPT_DIR/build-kernel-inner.sh:/workspace/build-kernel-inner.sh:ro" \
  -v "$SCRIPT_DIR/out:/workspace/dist" \
  -v kbuild_src:/workspace/kernel \
  -v kbuild_out:/workspace/out \
  -v kbuild_stage:/workspace/stage \
  -v kbuild_ccache:/workspace/ccache \
  -w /workspace \
  "$IMAGE_NAME" /bin/bash /workspace/build-kernel-inner.sh

ls -lh "$SCRIPT_DIR/out/"*.zip
