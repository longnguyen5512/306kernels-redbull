# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Overview

This is the Linux 4.19 kernel for the Pixel 4a 5G (`bramble`), Pixel 5 (`redfin`), and Pixel 5a (`barbet`) — all board `redbull` — with KernelSU-Next, SUSFS, and Droidspaces. This checkout is the **`17.0-pixel5`** branch of `longnguyen5512/306kernels-redbull` (`fork`), whose upstream (`origin`) is `306bobby-android/306kernels-redbull`; base branch `17.0` tracks crDroid's `android_kernel_google_redbull` 17.0 (LineageOS 24.0). It is the kernel for the Pixel 5 stack in `../pixel5-root-suite/`. This is a large kernel tree; `README.md` describes what the output zip flashes.

**This directory is a mount point for a case-sensitive APFS sparseimage** (created and mounted per the suite README's macOS clone steps). If it looks empty, the image isn't mounted. Never move or delete the sparseimage backing it.

## Build

Build **from this repo's own `docker/` directory**, the portable path on macOS (the kernel needs a case-sensitive FS and a Linux cross-toolchain):

```bash
cd docker && ./build.sh      # Kiri (with Kiri Forge) or Docker Desktop must be running
```

`docker/build.sh` computes the kernel source as its own parent (`$SCRIPT_DIR/..`), tars this tree into a Docker volume, and runs the real build logic at `.github/ci/`; the finished AnyKernel3 zip lands in `docker/out/`:
- `.github/ci/build.sh <tree> <out> <stage>`: `make O=<out> ARCH=arm64 LLVM=1 LLVM_IAS=1 redbull_defconfig Image.lz4 modules`, then stages `Image.lz4`, the stripped `*.ko`, and `version.txt`. Needs `CLANG_BIN` set. `KERNEL_LTO=full` (default) needs ~10 GB RAM for the single ld.lld link; `thin` is lighter and codegen-only. The GitHub CI (`.github/workflows/build.yml`) uses AOSP `clang-r596125` (the clang Lineage 24.0 uses) and adds swap; the Docker image uses Ubuntu's packaged clang/lld instead.
- `.github/ci/package.sh <stage> <zip>`: assembles the AnyKernel3 zip (AK3 templates in `.github/ci/ak3/`). It writes `Image.lz4` to `boot-files/` and every `*.ko` to `modules/vendor/lib/modules/`, so the flashed modules always match the kernel's vermagic.

`build_redbull.sh` / `build_redbull-gki.sh` at the repo root drive Google's in-tree `build/build.sh` with the `build.config.redbull.*` configs; they expect the full AOSP kernel-build superproject layout and are not the path the Docker build uses. The defconfig is `arch/arm64/configs/redbull_defconfig`.

There is no automated test suite. Changes are validated by booting the device and running Duck Detector / Play Integrity.

## Where the hiding/hardening patches live

KernelSU-Next and the stealth features are under `drivers/kernelsu/` (`feature/`, `runtime/`, `hook/`, `core/`, `selinux/`). SUSFS core is `fs/susfs.c`. The VFS drivers `fs/nomount/` (`CONFIG_NOMOUNT`, protocol `23`) and `fs/hybridmount/` (`CONFIG_HYBRIDMOUNT`, `hm1`) are both built in, but **at most one is live per boot**. Neither registers at boot: `add_key()` (`security/keys/keyctl.c`) calls `vfs_provider_prepare()` (`fs/vfs_provider.c`, `CONFIG_VFS_PROVIDER_SELECT`), which registers the driver whose KernelSU module (`nomount` / `hybrid_mount`) is installed or pending in `modules_update`, and neither when no module is. Built that way they declare no `MODULE_VERSION`, because a `/sys/module/<name>` entry alone makes the Hybrid Mount userspace treat the driver as present. `../redbull_duck_hide_kpm` finds `vfs_provider_prepare` in kallsyms to disable its fallback, and its selection rules mirror this file: **keep the wire protocols, that symbol and those rules in sync with the KPM and the userspace CLIs**.

## Patches to preserve across a rebase

`../pixel5-root-suite/PIXEL5_MODULE_UPDATE_NOTES.md` section 6 is the authoritative checklist. The essentials:

- `fs/susfs.c`: guard all four `kfree_rcu(old_bitmap, rcu)` with `if (old_bitmap)` (NULL-deref panic on 4.19).
- `drivers/kernelsu/feature/selinux_hide.c` + `security/selinux/*`: constant-time masking of `process:execmem` on `u:r:system_server:s0` for `uid >= 10000` (keeps HMA-OSS working without tripping DirtySepolicy); hide `xposed_file`/`adbroot`; block `/sys/fs/selinux/access` probes.
- `net/unix/af_unix.c` + `net/ipv4|ipv6`: `adb_tls_port` / `jdwp_allow_uids` module params (perm `0600`), `ksu_is_adb_hidden_port()`, hide ADB ports from `/proc/net/tcp*`, hide the `@jdwp-control` socket.
- `drivers/kernelsu/runtime/boot_event.c` + `ksud_integration.c`: stop `init_rc_hook` and `vfs_read_hook` at `on_post_fs_data()`.
- `fs/proc/version.c` (spoof `/proc/version` for apps) and `fs/proc/task_mmu.c` (sanitize webview mapping `mss`).

Most stealth logic gates on `uid >= 10000`. When touching SELinux/timing code, preserve the constant-time property — Duck Detector measures timing side-channels.
