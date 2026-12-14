#!/usr/bin/env bash
set -euo pipefail

if [[ -d /host-src ]]; then
  echo "=== Syncing kernel source (/host-src -> /workspace/kernel) ==="
  [[ -d /workspace/kernel ]] || mkdir -p /workspace/kernel
  rsync -a --delete --delete-excluded \
    --exclude='.git' \
    --exclude='docker/out' \
    --exclude='docker/stage' \
    /host-src/ /workspace/kernel/
fi

cd /workspace/kernel

if [[ "${CLEAN:-1}" == "1" ]]; then
  echo "=== Cleaning /workspace/out ==="
  rm -rf /workspace/out/* /workspace/out/.[!.]* /workspace/out/..?* 2>/dev/null || true
fi

if [[ "${USE_CCACHE:-1}" == "1" ]]; then
  [[ -d "${CCACHE_DIR:-/workspace/ccache}" ]] || mkdir -p "${CCACHE_DIR:-/workspace/ccache}"
  export CLANG_BIN=/usr/local/ccache-clang
else
  export CLANG_BIN=/usr/bin
fi

echo "=== Building kernel (KERNEL_LTO=${KERNEL_LTO:-thin}, USE_CCACHE=${USE_CCACHE:-1}, nproc=$(nproc)) ==="
.github/ci/build.sh /workspace/kernel /workspace/out /workspace/stage/pkg

VER=$(cat /workspace/stage/pkg/version.txt)
SHA="${KERNEL_SHA:-$(git rev-parse --short=7 HEAD 2>/dev/null || echo "local")}"
DATE=$(date -u +%Y%m%d)
ZIP_NAME="306kernels-redbull-${VER}-${DATE}-${SHA}.zip"

echo "=== Packaging ${ZIP_NAME} ==="
[[ -d /workspace/dist ]] || mkdir -p /workspace/dist
.github/ci/package.sh /workspace/stage/pkg "/workspace/dist/${ZIP_NAME}"

if [[ "${USE_CCACHE:-1}" == "1" ]]; then
  echo "=== ccache stats ==="
  ccache -s
fi

echo "=== Done: out/${ZIP_NAME} ==="
