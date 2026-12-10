---
name: solvox-devcontainer
description: Build and use the pinned solvox-devcontainer:m1 image, then run the Milestone 1 CMake preset, formatting, static-analysis, STM32 budget, zero-heap, and architecture-boundary verification commands for daleondev/Solvox.
---

# Solvox DevContainer Skill

Verified Milestone 1 build and verification workflow for `daleondev/Solvox`.

## Repository & Toolchain Context

- **Image:** `solvox-devcontainer:m1`
- **Container workspace:** `/workspaces/Solvox`
- **Host compilers:** GCC/G++ 11
- **ARM compiler:** `arm-none-eabi-g++`
- **LLVM tools:** Clang/Clang Tidy/Clang Format 19.1.1
- **CMake generator:** Ninja
- **Preset source of truth:** `CMakePresets.json`
- **Custom static-analysis plugin:** `build/tools/tools/clang-tidy/custom-style.so`

Run all commands below from the repository root unless a section says otherwise.

---

## 1. Building the Milestone 1 DevContainer

Build the pinned image with the repository's `.devcontainer` build context:

```bash
docker build -t solvox-devcontainer:m1 -f .devcontainer/Dockerfile .devcontainer
```

The image intentionally provides the M1 host and ARM toolchains but excludes Qt 6 and CUDA.

---

## 2. Running Commands Inside the DevContainer

Use this invocation for every command run in the image:

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/workspaces/Solvox" -w /workspaces/Solvox solvox-devcontainer:m1 bash -euo pipefail -c '...'
```

Replace `...` with a command such as `cmake --preset tools`. For a small multi-command check:

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/workspaces/Solvox" -w /workspaces/Solvox solvox-devcontainer:m1 bash -euo pipefail -c '
  cmake --version
  arm-none-eabi-g++ --version
  clang-tidy --version
'
```

### Host/container `build/` hygiene

Presets write directly to `build/<preset>/`, and the container bind-mounts that directory from the host.

- Do not reuse a preset's build tree between host and container toolchains, or between materially different container versions.
- Before switching toolchain contexts, remove only the affected preset tree on the host:

  ```bash
  rm -rf "build/<preset>"
  ```

- Do not manually edit `build/` or treat its contents as portable.
- The explicit `-u "$(id -u):$(id -g)"` keeps container-created artifacts owned by the host user; do not omit it and later run builds against root-owned cache files.

---

## 3. Building the Shared `clang-tidy` Plugin Once

Configure and build the `tools` preset before running static analysis:

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/workspaces/Solvox" -w /workspaces/Solvox solvox-devcontainer:m1 bash -euo pipefail -c '
  cmake --preset tools
  cmake --build --preset tools
  test -f build/tools/tools/clang-tidy/custom-style.so
'
```

Reuse that plugin for all host and ARM `clang-tidy` invocations in M1.

---

## 4. Configuring, Building, and Testing M1 Presets

Always configure with the root presets; do not replace preset cache variables with ad-hoc flags.

### STM32 motion firmware

These presets cross-compile firmware and have no CTest suite:

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/workspaces/Solvox" -w /workspaces/Solvox solvox-devcontainer:m1 bash -euo pipefail -c '
  for preset in motion-stm32-debug motion-stm32-release; do
    cmake --preset "$preset"
    cmake --build --preset "$preset"
  done
'
```

### Desktop motion

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/workspaces/Solvox" -w /workspaces/Solvox solvox-devcontainer:m1 bash -euo pipefail -c '
  for preset in motion-desktop-debug motion-desktop-release; do
    cmake --preset "$preset"
    cmake --build --preset "$preset"
    ctest --preset "$preset" --output-on-failure
  done
'
```

### Desktop scanner

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/workspaces/Solvox" -w /workspaces/Solvox solvox-devcontainer:m1 bash -euo pipefail -c '
  for preset in scanner-desktop-debug scanner-desktop-release; do
    cmake --preset "$preset"
    cmake --build --preset "$preset"
    ctest --preset "$preset" --output-on-failure
  done
'
```

### Headless client

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/workspaces/Solvox" -w /workspaces/Solvox solvox-devcontainer:m1 bash -euo pipefail -c '
  for preset in client-debug client-release; do
    cmake --preset "$preset"
    cmake --build --preset "$preset"
    ctest --preset "$preset" --output-on-failure
  done
'
```

`client-debug` and `client-release` set `SVX_BUILD_DESKTOP_QT=OFF`; the M1 DevContainer therefore verifies the headless client only.

### Simulation

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/workspaces/Solvox" -w /workspaces/Solvox solvox-devcontainer:m1 bash -euo pipefail -c '
  for preset in simulation-debug simulation-release; do
    cmake --preset "$preset"
    cmake --build --preset "$preset"
    ctest --preset "$preset" --output-on-failure
  done
'
```

### Presets not provided by the M1 DevContainer

- `cuda-core-jetson` requires the production CUDA 10.2/GCC 8/aarch64 environment.
- `cuda-core-jetson-check` is the CUDA 10.2/GCC 8 Tier 2 compile check and is run from its dedicated CUDA environment.
- `cuda-core-desktop` is a supplemental manual GPU SIL preset requiring CUDA 11.8–12.x and the `53-virtual` architecture; it does not replace Tier 2 or on-device Tier 3 verification.
- `scanner-jetson-debug` and `scanner-jetson-release` require the Jetson cross-toolchain and production integration environment.

These presets remain intentionally unavailable in `solvox-devcontainer:m1`, because the image excludes CUDA and Jetson-specific dependencies.

Configure the scanner presets outside the DevContainer only after installing the prebuilt production
`cuda_core` artifact. Pass its prefix explicitly so the preset can import the expected `include/` and
`lib/libsvx_cuda_core.a` paths:

```bash
cmake --preset scanner-jetson-debug \
  -DSVX_PREBUILT_CUDA_CORE_DIR=/absolute/path/to/cuda-core-install
cmake --build --preset scanner-jetson-debug

cmake --preset scanner-jetson-release \
  -DSVX_PREBUILT_CUDA_CORE_DIR=/absolute/path/to/cuda-core-install
cmake --build --preset scanner-jetson-release
```

---

## 5. Checking STM32 Flash, Static RAM, and Zero-Heap Linkage

For both STM32 configurations, the ELF must remain within **128 KiB Flash** and **32 KiB static RAM**. The check also rejects heap allocation, Newlib `_sbrk`, static-guard, and `atexit` runtime symbols:

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/workspaces/Solvox" -w /workspaces/Solvox solvox-devcontainer:m1 bash -euo pipefail -c '
  for preset in motion-stm32-debug motion-stm32-release; do
    cmake --preset "$preset"
    cmake --build --preset "$preset"
    elf="build/$preset/src/firmware/motion/svx_firmware_motion.elf"
    test -f "$elf"
    arm-none-eabi-size --format=berkeley "$elf"
    python3 - "$elf" <<'\''PY'\''
import subprocess
import sys

elf = sys.argv[1]
output = subprocess.run(
    ["arm-none-eabi-size", "--format=berkeley", elf],
    check=True,
    capture_output=True,
    text=True,
).stdout
rows = [line.split() for line in output.splitlines() if line.strip()]
if len(rows) < 2 or len(rows[1]) < 3:
    raise SystemExit(f"unexpected arm-none-eabi-size output:\n{output}")
text, data, bss = (int(value) for value in rows[1][:3])
flash = text + data
static_ram = data + bss
print(f"{elf}: Flash={flash} B, static RAM={static_ram} B")
if flash > 131072:
    raise SystemExit(f"Flash budget exceeded: {flash} > 131072")
if static_ram > 32768:
    raise SystemExit(f"static RAM budget exceeded: {static_ram} > 32768")
PY

    set +e
    nm_output="$(arm-none-eabi-nm "$elf")"
    nm_rc=$?
    set -e
    if (( nm_rc != 0 )); then
      exit "$nm_rc"
    fi
    if printf "%s\n" "$nm_output" | grep -E '\''(^|[[:space:]])(malloc|free|calloc|realloc|_malloc_r|_free_r|_calloc_r|_realloc_r|_sbrk|_(malloc|free|calloc|realloc|sbrk)_r|_Znwj|_Znaj|_Zn[wa]j[[:alnum:]_]*|__cxa_guard_acquire|__cxa_atexit|__aeabi_atexit)(@[^[:space:]]+)?$'\''; then
      echo "Forbidden heap/runtime symbol found in $elf" >&2
      exit 1
    else
      grep_rc=$?
      if (( grep_rc >= 2 )); then
        exit "$grep_rc"
      fi
    fi
  done
'
```

The STM32 build itself also runs the same `arm-none-eabi-nm` hardening check as a post-build command; the explicit check above makes both firmware presets and its pass/fail status visible.

---

## 6. Checking Source and CMake Formatting

Check all tracked C/C++/CUDA and CMake files exactly as CI does:

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/workspaces/Solvox" -w /workspaces/Solvox solvox-devcontainer:m1 bash -euo pipefail -c '
  mapfile -d "" clang_files < <(
    git ls-files -z -- \
      "*.c" "*.cc" "*.cpp" "*.cxx" "*.h" "*.hh" "*.hpp" "*.hxx" "*.cu" "*.cuh"
  )
  test "${#clang_files[@]}" -gt 0
  clang-format --dry-run --Werror "${clang_files[@]}"

  mapfile -d "" cmake_files < <(
    git ls-files -z -- \
      "CMakeLists.txt" ":(glob)**/CMakeLists.txt" ":(glob)**/*.cmake"
  )
  test "${#cmake_files[@]}" -gt 0
  cmake-format --check "${cmake_files[@]}"
'
```

To format modified files:

```bash
clang-format -i <modified_c_cpp_cuda_files>
cmake-format -i <modified_cmake_files>
```

Run the formatting commands inside `solvox-devcontainer:m1`, then repeat the dry-run checks before completion.

---

## 7. Running `clang-tidy` for Host Compile Databases

Build the `tools` plugin and configure all host presets first. This invocation analyzes every translation unit in the five host debug databases exactly as CI does:

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/workspaces/Solvox" -w /workspaces/Solvox solvox-devcontainer:m1 bash -euo pipefail -c '
  plugin="build/tools/tools/clang-tidy/custom-style.so"
  for preset in tools motion-desktop-debug scanner-desktop-debug client-debug simulation-debug; do
    python3 - "$preset" "$plugin" <<'\''PY'\''
import json
import pathlib
import subprocess
import sys

preset, plugin = sys.argv[1:]
database = pathlib.Path("build") / preset / "compile_commands.json"
entries = json.loads(database.read_text())
sources = [entry["file"] for entry in entries]
if not sources:
    raise SystemExit(f"{database} has no translation units")
print(f"clang-tidy: {preset} ({len(sources)} translation units)")
subprocess.run(
    [
        "clang-tidy",
        f"--load={plugin}",
        "-p",
        str(database.parent),
        *sources,
    ],
    check=True,
)
PY
  done
'
```

Do not run `clang-tidy` on `.cu`/`.cuh`; use `clang-format` plus the dedicated CUDA Tier 2 compile check.

---

## 8. Running ARM Cortex-M4F Hard-Float `clang-tidy`

The ARM Newlib C++ include locations are discovered dynamically with the configured `arm-none-eabi-g++`. Preserve the `-mcpu=cortex-m4`, `-mthumb`, `-mfpu=fpv4-sp-d16`, and `-mfloat-abi=hard` query, skip GCC-owned include paths, and pass each remaining path as `-isystem`:

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/workspaces/Solvox" -w /workspaces/Solvox solvox-devcontainer:m1 bash -euo pipefail -c '
  plugin="build/tools/tools/clang-tidy/custom-style.so"
  ARM_SYSROOT="$(arm-none-eabi-g++ -print-sysroot)"
  ARM_SYSROOT="${ARM_SYSROOT:-${ARM_NONE_EABI_SYSROOT}}"
  arm_include_output="$(
    arm-none-eabi-g++ \
      -mcpu=cortex-m4 \
      -mthumb \
      -mfpu=fpv4-sp-d16 \
      -mfloat-abi=hard \
      -std=c++20 \
      -E -x c++ - -v </dev/null 2>&1
  )"
  mapfile -t arm_include_raw < <(
    printf "%s\n" "$arm_include_output" |
      awk '\''
        /#include <\.\.\.> search starts here:/ { inside = 1; next }
        /^End of search list\.$/ { inside = 0 }
        inside { sub(/^[[:space:]]+/, ""); print }
      '\''
  )
  arm_include_paths=()
  for path in "${arm_include_raw[@]}"; do
    path="$(realpath -m "$path")"
    case "$path" in
      */lib/gcc/*) continue ;;
    esac
    arm_include_paths+=("$path")
  done
  if (( ${#arm_include_paths[@]} < 3 )); then
    echo "Expected at least 3 non-GCC ARM C++ include paths" >&2
    exit 1
  fi
  printf "ARM clang-tidy includes:\n"
  printf "  %s\n" "${arm_include_paths[@]}"
  python3 - "$plugin" "$ARM_SYSROOT" "${arm_include_paths[@]}" <<'\''PY'\''
import json
import pathlib
import subprocess
import sys

plugin, sysroot, *include_paths = sys.argv[1:]
database = pathlib.Path("build/motion-stm32-debug/compile_commands.json")
entries = json.loads(database.read_text())
sources = [entry["file"] for entry in entries]
if not sources:
    raise SystemExit(f"{database} has no translation units")
print(f"clang-tidy: motion-stm32-debug ({len(sources)} translation units)")
extra_include_args = [
    argument
    for path in include_paths
    for argument in ("--extra-arg=-isystem", f"--extra-arg={path}")
]
subprocess.run(
    [
        "clang-tidy",
        f"--load={plugin}",
        "-p",
        str(database.parent),
        "--extra-arg=--target=arm-none-eabi",
        f"--extra-arg=--sysroot={sysroot}",
        *extra_include_args,
        *sources,
    ],
    check=True,
)
PY
'
```

The `motion-stm32-debug` preset must be configured before running this command so `build/motion-stm32-debug/compile_commands.json` exists.

---

## 9. Enforcing Architectural Decoupling and SIL Boundaries

All four grep gates must return no matches:

```bash
grep -rEn '#include .*(cuda_core|librealsense2|spidev|gpiod|firmware/)' src/apps/client/ src/shared/api/client/
grep -rEn '#include <Q' src/firmware/
grep -rEn 'api/simulation|hal/desktop|osal/desktop' src/firmware/motion/app src/firmware/motion/hal/concepts.hpp src/firmware/motion/hal/stm32 src/firmware/motion/osal/concepts.hpp src/firmware/motion/osal/stm32 src/firmware/scanner/platform/jetson src/apps/client/
grep -rEn '#include .*(firmware/|apps/client/)' src/apps/simulation/ src/shared/api/simulation/
```

For copy-paste execution that treats an unexpected grep error differently from a successful no-match result, use:

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/workspaces/Solvox" -w /workspaces/Solvox solvox-devcontainer:m1 bash -euo pipefail -c '
  set +e
  grep -rEn '\''#include .*(cuda_core|librealsense2|spidev|gpiod|firmware/)'\'' src/apps/client/ src/shared/api/client/
  rc=$?
  set -e
  if (( rc >= 2 )); then
    exit "$rc"
  elif (( rc == 0 )); then
    exit 1
  fi

  set +e
  grep -rEn '\''#include <Q'\'' src/firmware/
  rc=$?
  set -e
  if (( rc >= 2 )); then
    exit "$rc"
  elif (( rc == 0 )); then
    exit 1
  fi

  set +e
  grep -rEn '\''api/simulation|hal/desktop|osal/desktop'\'' src/firmware/motion/app src/firmware/motion/hal/concepts.hpp src/firmware/motion/hal/stm32 src/firmware/motion/osal/concepts.hpp src/firmware/motion/osal/stm32 src/firmware/scanner/platform/jetson src/apps/client/
  rc=$?
  set -e
  if (( rc >= 2 )); then
    exit "$rc"
  elif (( rc == 0 )); then
    exit 1
  fi

  set +e
  grep -rEn '\''#include .*(firmware/|apps/client/)'\'' src/apps/simulation/ src/shared/api/simulation/
  rc=$?
  set -e
  if (( rc >= 2 )); then
    exit "$rc"
  elif (( rc == 0 )); then
    exit 1
  fi
'
```

---

## 10. Verifying the Skill and Patch

From the repository root, confirm that the skill exists and that the patch has no whitespace errors:

```bash
test -f .github/skills/solvox-devcontainer/SKILL.md
git diff --check
```
