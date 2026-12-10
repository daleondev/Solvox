---
name: solvox-devcontainer
description: Build the pinned Solvox development container and run the repository CI, formatting, static-analysis, STM32 budget, zero-heap, and architecture-boundary checks.
---

# Solvox DevContainer Skill

Run all commands from the repository root. `./scripts/devcontainer.sh`
bind-mounts the repository at `/workspaces/Solvox` as the host UID/GID and uses
`solvox-devcontainer:m1` unless `SVX_DEVCONTAINER_IMAGE` overrides it.

## Build and enter the container

```bash
./scripts/devcontainer.sh build
./scripts/devcontainer.sh shell
```

The image intentionally excludes Qt 6 and CUDA. Non-interactive commands must
use the host wrapper so container-created files remain host-owned:

```bash
./scripts/devcontainer.sh run <command> [args...]
```

## Complete verification sequence

```bash
./scripts/devcontainer.sh run ./scripts/check_toolchain.sh --assert-no-qt
./scripts/devcontainer.sh run ./scripts/format.sh --check
./scripts/devcontainer.sh run ./scripts/check_boundaries.sh
./scripts/devcontainer.sh run ./scripts/build_presets.sh --no-test tools
./scripts/devcontainer.sh run ./scripts/build_presets.sh --no-test motion-stm32-debug motion-stm32-release
./scripts/devcontainer.sh run ./scripts/verify_stm32_elf.py motion-stm32-debug motion-stm32-release
./scripts/devcontainer.sh run ./scripts/build_presets.sh --test motion-desktop-debug motion-desktop-release
./scripts/devcontainer.sh run ./scripts/build_presets.sh --test scanner-desktop-debug scanner-desktop-release
./scripts/devcontainer.sh run ./scripts/check_toolchain.sh --assert-no-qt
./scripts/devcontainer.sh run ./scripts/build_presets.sh --test client-debug client-release
./scripts/devcontainer.sh run ./scripts/build_presets.sh --test simulation-debug simulation-release
./scripts/devcontainer.sh run ./scripts/run_clang_tidy.py --host-only
./scripts/devcontainer.sh run ./scripts/run_clang_tidy.py --arm-only
```

Use `./scripts/build_presets.sh --clean <preset>...` for a clean build.
Presets write to `build/<preset>/`; never reuse a build tree across materially
different container toolchains and do not edit generated contents.

## Targeted formatting

```bash
./scripts/devcontainer.sh run ./scripts/format.sh --check -- <file>...
./scripts/devcontainer.sh run ./scripts/format.sh --fix -- <file>...
```

The formatter classifies C/C++/CUDA and CMake inputs. Preserve `clang-format`,
`cmake-format`, and the zero-warning policy. `.cu`/`.cuh` files are formatted but
never passed to `clang-tidy`; their compile gate is the separate CUDA 10.2/GCC
8/C++14/`sm_53` Tier 2 environment.

## Architectural and toolchain invariants

- `scripts/build_presets.sh` uses `CMakePresets.json` as the source of truth and
  verifies `build/tools/tools/clang-tidy/custom-style.so` before analysis.
- STM32 verification enforces 128 KiB Flash, 32 KiB static RAM, zero forbidden
  heap/runtime symbols, and no desktop or simulation source leakage.
- ARM clang-tidy discovers Cortex-M4F hard-float Newlib/system include paths,
  resolves them before filtering GCC-owned paths, and supplies the ARM target
  and sysroot explicitly.
- The four boundary gates prevent client/Qt/simulation/firmware coupling.
- Client presets remain headless because the M1 image has no Qt SDK. Jetson and
  CUDA production presets require their dedicated Yocto/CUDA environments and
  remain outside this image.
- Keep preset contracts, safety budgets, protocol/ABI versions, and domain
  boundaries unchanged unless the controlled architecture-update process is
  followed.
