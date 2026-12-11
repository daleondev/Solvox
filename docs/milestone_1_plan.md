# Milestone 1 Implementation Plan: Foundation & Tooling

> **Target Specification:** `docs/PROJECT_SPEC.md` (§3, §5, §6, §7, §8)  
> **Hardware Bring-Up Reference:** `docs/jetson_bringup.md`  
> **Status:** Ready for Implementation  
> **Milestone Exit Gate:** All 5 exit criteria in `docs/PROJECT_SPEC.md` §7 (Milestone 1) verified with CI run artifacts and captured `ttyS0` hardware logs.

---

## 1. Overview & Scope

### 1.1 Goal of Milestone 1
Milestone 1 (**"Foundation & Tooling"**) establishes the reproducible build, static-analysis, continuous-integration, and bootloader foundation for the entire Solvox monorepo before any cross-module protocol or application logic is written:

1. **Deterministic Toolchain Container (`.devcontainer/`):** A single Docker image shared by local VS Code DevContainers and GitHub Actions CI, pinning `cmake`, `ninja`, `gcc-11`/`g++-11`, `gcc-arm-none-eabi`, `clang-format`, `clang-tidy` + LLVM/Clang development libraries (compatible with the custom `tools/clang-tidy/` plugin), and GoogleTest/GoogleMock—intentionally **without** a Qt SDK or GPU driver stack.
2. **Orthogonal Preset Matrix (`CMakePresets.json` + Root CMake):** The `SVX_TARGET`, `SVX_MOTION_PLATFORM`, `SVX_SCANNER_PLATFORM`, and `SVX_BUILD_TESTS` matrix declares `tools`; motion STM32/desktop debug/release; scanner Jetson/desktop debug/release; `cuda-core-jetson`, `cuda-core-jetson-check`, and `cuda-core-desktop`; and client/simulation debug/release. Every preset uses `build/${presetName}` and exports compile commands. Qt probing is confined to `client-*`.
3. **STM32G431 Bare-Metal Baseline (`src/firmware/motion/`):** Minimal Cortex-M4F startup, linker script enforcing the **128 KiB Flash / 32 KiB SRAM** hardware budget (`STM32G431CBT6`/`CBU6`), zero-heap linker discipline, and full §3 `-Werror` compiler flags.
4. **Automated PR Gatekeeping (`.github/workflows/ci.yml`):** Automated formatting, `clang-tidy` (with the once-built `build/tools/tools/clang-tidy/custom-style.so`), host tests, ARM cross-compile + size reporting, headless client API/core tests, updated decoupling/SIL grep gates, and one-time negative CI verification.
5. **Standalone Jetson Nano Hardware Boot Baseline (P3449 DevKit):** Clean QSPI NOR flash of stock L4T R32.7.6 via `USB0` Force Recovery on the microSD-defective `P3448-0000` module, followed by **≥ 10 consecutive cold boots** via U-Boot distro-boot to M.2 NVMe (`Scanning nvme 0:1`) with full `ttyS0` logs captured and recorded in `docs/jetson_bringup.md` §4.
6. **Unified Repository Skeleton:** First-party code lives below `src/` in motion, scanner, client, and simulation modules plus the three shared contracts; `yocto/meta-solvox/` is the top-level BSP exception replacing the former firmware-local Yocto tree.

### 1.2 Current Repository Baseline & Dependencies
* **Upstream Milestone Dependencies:** None. Milestone 1 is the root of the §7 dependency graph and unblocks Milestone 2 (SPI protocol), Milestone 3 (`svx::api::client` TCP contract), and Milestone 5 (`cuda_core_api.h` C-ABI).
* **Already Present in Repository:**
  * Formatting & lint configs: `.clang-format`, root `.clang-tidy`, nested domain overrides colocated under the unified `src/` tree, and `.cmake-format.json`.
  * Custom `clang-tidy` plugin sources: `tools/clang-tidy/CMakeLists.txt` and `tools/clang-tidy/BraceInitializationCheck.cpp` (`custom-brace-initialization` registered in module `custom-style`).
  * Release branch policy workflow: `.github/workflows/branch-policy.yml` (`enforce-release-to-main` on PRs targeting `main`).
  * Governance & specs: `docs/PROJECT_SPEC.md`, `docs/jetson_bringup.md`, `.github/copilot-instructions.md`, `.github/skills/solvox-gitflow/SKILL.md`, and `.github/agents/*.agent.md`.

### 1.3 Explicitly Out of Scope (Deferred to M2–M12)
* **M2:** `docs/protocol_spec.md` and real Jetson ↔ STM32 framing in `src/firmware/shared/protocol/` (`svx::firmware::protocol`).
* **M3:** `docs/desktop_api_spec.md` and real PC ↔ Jetson codec in `src/shared/api/client/` (`svx::api::client`).
* **M4:** FreeRTOS integration in `src/firmware/motion/osal/stm32/`, LL drivers in `hal/stm32/`, planner in `app/`, desktop SIL backend, and `motion-desktop-*` verification.
* **M5 & M6:** `cuda_core_api.h`, `cuda-core-jetson-check` Tier 2 Docker build, the aarch64 `cuda-core-jetson` production artifact, `.cu` pipeline, CPU reference, and manual `cuda-core-desktop`.
* **M7:** `src/apps/simulation/`, `src/shared/api/simulation/`, RealSense/libgpiod scanner platform, `desktop_link`, and independently launched SIL processes.
* **M8:** Qt 6 client in `src/apps/client/{qt,qml,shaders}/`, `tools/mock_device/`, and `client-*` workflows.
* **M9:** Yocto Kirkstone + `meta-tegra` BSP in `yocto/meta-solvox/`, USB0 ConfigFS Ethernet gadget, and Tier 3 on-device RAM/GPU tests.
* **M10:** Custom 4-layer KiCad carrier PCB (`hardware/`), electrical bring-up, and direct `PCIE0` Gen2 x4 re-verification on the custom carrier (already baseline-proven on Turing Pi 2 in `docs/jetson_bringup.md` §3—**not repeated in M1**).
* **M11:** 3D-printed mechanical construction & rig assembly (`mechanical/`).
* **M12:** Complete system integration, calibration, and `v1.0.0` release packaging.

### 1.4 Living Architecture & Spec Impact Classification (`docs/PROJECT_SPEC.md` §8)
* **Classification:** All Milestone 1 deliverables are **foundational tooling and module-internal skeleton scaffolding** implementing `docs/PROJECT_SPEC.md` §3, §5, §6, and §7 as written, plus hardware verification check-offs in `docs/jetson_bringup.md` §4.
* **Cross-Module Contracts Affected:** The tree/preset restructuring is a system-level architecture decision recorded in `docs/PROJECT_SPEC.md` §8.4; wire/API/C-ABI versions and PCB revision remain unchanged.

---

## 2. Ordered Step-by-Step Breakdown

### Step 1: Reproducible DevContainer & Pinned CI Toolchain Image (`.devcontainer/`)

#### Objective & Rationale
Establish a single, version-pinned Linux container image used identically by local developers and CI. It eliminates host drift and guarantees the base runner has no Qt SDK (so `client-debug` can prove its headless core/API subset is Qt-free).

#### Files / Artifacts to Create or Update
* `.devcontainer/Dockerfile`
* `.devcontainer/devcontainer.json`

#### Key Technical Details & Constraints
1. **Base OS & Core Build Tooling:**
   * Base image: Ubuntu `22.04` or `24.04` LTS pinned by tag/digest (`DEBIAN_FRONTEND=noninteractive`).
   * Host compiler: **GCC 11+** (`gcc-11`, `g++-11`, with explicit selection for host motion/scanner/client/simulation presets).
   * Build & test tools: `cmake` (≥ 3.25 for `CMakePresets.json` v6), `ninja-build`, `git`, `python3`, `python3-pip` / `cmakelang` (`cmake-format` matching `.cmake-format.json`), `pkg-config`, and `ca-certificates`.
   * Unit test framework: `libgtest-dev` and `libgmock-dev` (or a pre-built system install of GoogleTest/GoogleMock ≥ 1.12 so `find_package(GTest CONFIG REQUIRED)` / `find_package(GTest REQUIRED)` works offline inside CI without `FetchContent` network fetches).
2. **ARM Bare-Metal Toolchain (`src/firmware/motion`):**
   * Install `gcc-arm-none-eabi`, `binutils-arm-none-eabi`, `libnewlib-arm-none-eabi`, and `libstdc++-arm-none-eabi-newlib` (must support `-std=c++20`, `cortex-m4`, `fpv4-sp-d16`, `-mfloat-abi=hard`).
   * Export or document the deterministic ARM sysroot path (e.g., `ARM_NONE_EABI_SYSROOT=/usr/lib/arm-none-eabi`, verifiable via `arm-none-eabi-gcc -print-sysroot` or `-print-file-name=include`) for `clang-tidy` cross-target linting (`--extra-arg=--sysroot=...`).
3. **Pinned LLVM/Clang Installation & `tools/clang-tidy/CMakeLists.txt` Compatibility (CRITICAL):**
   * Install the **Ubuntu-native LLVM 19.1.1 package set** (package epoch/version **`1:19.1.1-1ubuntu1~24.04.2`**) as a single pinned toolchain, because root `.clang-tidy` references `cppcoreguidelines-pro-bounds-avoid-unchecked-container-access`, `cuda_core/.clang-tidy` references `modernize-use-std-print`, and `.clang-format` sets `Standard: Latest`:
     * `clang-19`, `clang-format-19`, `clang-tidy-19`, `llvm-19-dev`, `libclang-19-dev`, `libclang-cpp19-dev`.
   * Satisfy every discovery invariant in `tools/clang-tidy/CMakeLists.txt`:
     * `/usr/lib/llvm-19/bin` MUST simultaneously contain `llvm-config`, `clang-tidy`, and `run-clang-tidy`.
     * `llvm-config --cmakedir` (`/usr/lib/llvm-19/lib/cmake/llvm`) MUST contain `LLVMConfig.cmake`, and `../clang/ClangConfig.cmake` (`/usr/lib/llvm-19/lib/cmake/clang/ClangConfig.cmake`) MUST exist.
     * `llvm-config --version` (`X.Y.Z`) MUST match the `LLVM version X.Y.Z` string emitted by `clang-tidy --version` (`VERSION_EQUAL`), and `find_package(LLVM "${_llvm_version}" EXACT REQUIRED CONFIG)` + `find_package(Clang "${_llvm_version}" EXACT REQUIRED CONFIG)` must resolve `clang-cpp` and `LLVM` shared libraries.
   * Register `/usr/bin/clang-format`, `/usr/bin/clang-tidy`, and `/usr/bin/run-clang-tidy` via `update-alternatives` (or prepend `/usr/lib/llvm-19/bin` to `ENV PATH` and set `ENV CLANG_TOOLCHAIN_BIN_DIR=/usr/lib/llvm-19/bin`) so CLI invocations and CMake plugin discovery always select the exact same LLVM binary set.
4. **Strict Exclusion of Qt & Host Graphics/GPU Stacks:**
   * Do **not** install Qt 6 development or CUDA packages. Headless client core/API tests must run in the clean base CI environment (Exit Criterion 4).
5. **`.devcontainer/devcontainer.json`:**
   * Build from `./Dockerfile`, configure non-root `vscode` / `ubuntu` user, mount workspace at `/workspaces/Solvox`, and pre-configure VS Code extensions (`ms-vscode.cpptools`, `ms-vscode.cmake-tools`, `llvm-vs-code-extensions.vscode-clangd` optional) aligned with `.vscode/settings.json`.

#### Verification Command(s) / Done Criteria
```bash
docker build -t solvox-devcontainer:m1 -f .devcontainer/Dockerfile .devcontainer
docker run --rm solvox-devcontainer:m1 bash -c '
  set -euo pipefail
  cmake --version
  ninja --version
  gcc-11 --version
  g++-11 --version
  arm-none-eabi-g++ --version
  clang-format --version
  clang-tidy --version
  /usr/lib/llvm-19/bin/llvm-config --version
  test -x /usr/lib/llvm-19/bin/run-clang-tidy
  ! dpkg -l | grep -E "qt6-(base|declarative)-dev"
'
```
* **Done Criteria:** Image builds cleanly; `clang-format --version`, `clang-tidy --version`, and `llvm-config --version` report the identical `X.Y.Z` LLVM version; no Qt 6 SDK packages are present.

---

### Step 2: Root CMake Build Graph, ARM Toolchain File & Orthogonal Presets

#### Objective & Rationale
Declare the complete `CMakePresets.json` contract from `docs/PROJECT_SPEC.md`
§5.1 so every independently built executable/library has one target identity,
one optional platform choice, and one test switch—without aggregate
desktop/simulation presets or cross-domain leakage.

#### Files / Artifacts to Create or Update
* `CMakePresets.json`
* `CMakeLists.txt` (repository root)
* `cmake/toolchains/arm-none-eabi-stm32g431.cmake`
* `cmake/SolvoxCompilerWarnings.cmake` (shared warning/standard helper)

#### Key Technical Details & Constraints
1. **Required configure/build/test presets:**
   * Declare a hidden base preset (`"name": "base"`, `"hidden": true`, `"generator": "Ninja"`, `"binaryDir": "${sourceDir}/build/${presetName}"`, `"cacheVariables": { "CMAKE_EXPORT_COMPILE_COMMANDS": "ON" }`).
   * Declare the complete orthogonal matrix:

   | Preset Name | Compiler / Toolchain | Key Cache Variables & Platform Seams | M1 Role |
   | :--- | :--- | :--- | :--- |
   | `tools` | Host GCC/Clang development libraries | `SVX_TARGET=tools`, `SVX_BUILD_TESTS=OFF` | Build `custom-style.so` once |
   | `motion-stm32-debug`, `motion-stm32-release` | ARM toolchain | `SVX_TARGET=motion`, `SVX_MOTION_PLATFORM=stm32` | **CI build/size gate** |
   | `motion-desktop-debug`, `motion-desktop-release` | Host GCC 11+ | `SVX_TARGET=motion`, `SVX_MOTION_PLATFORM=desktop` | Host tests + independent SIL process |
   | `scanner-jetson-debug`, `scanner-jetson-release` | GCC 11+ | `SVX_TARGET=scanner`, `SVX_SCANNER_PLATFORM=jetson` | Consumes prebuilt Jetson CUDA C-ABI library |
   | `scanner-desktop-debug`, `scanner-desktop-release` | Host GCC 11+ | `SVX_TARGET=scanner`, `SVX_SCANNER_PLATFORM=desktop` | CPU-reference host tests + independent SIL process |
   | `cuda-core-jetson` | Aarch64 CUDA 10.2 `nvcc` + GCC 8 | `SVX_TARGET=cuda-core`, C++14, `sm_53` | Production artifact build/install for `scanner-jetson` and Tier 3 |
   | `cuda-core-jetson-check` | x86_64 CUDA 10.2 `nvcc` + GCC 8 | `SVX_TARGET=cuda-core`, C++14, `sm_53`, host-arch check opt-in | Tier 2 compile-only Docker gate; no install |
   | `cuda-core-desktop` | CUDA 11.8–12.x | `SVX_TARGET=cuda-core`, C++14, `53-virtual` | Manual desktop GPU SIL |
   | `client-debug`, `client-release` | Host C++20; Qt ≥ 6.5 when Qt enabled | `SVX_TARGET=client` | Headless core/API tests plus Qt build |
   | `simulation-debug`, `simulation-release` | Host GCC 11+ | `SVX_TARGET=simulation` | Native headless world/process launcher |

2. **Platform-Seam & Branch Isolation Rules:**
   * Validate `SVX_TARGET` and platform values; `SVX_MOTION_PLATFORM` is only valid for motion and `SVX_SCANNER_PLATFORM` only for scanner. Debug/test configurations set `SVX_BUILD_TESTS=ON`; production release/CUDA-prebuild configurations may set it `OFF`.
   * **Qt Isolation Rule:** `find_package(Qt6 ...)` occurs only in `client-*` branch, with `SVX_QT6_PREFIX` appended to `CMAKE_PREFIX_PATH`. Headless API/core tests must not require Qt.
   * **SIL Isolation Rule:** motion STM32 never adds `hal/desktop`, `osal/desktop`, or `src/shared/api/simulation`; scanner Jetson never compiles `platform/desktop`. `svx_simulation` connects to independently built binaries and must not include firmware or client implementation headers.
   * **Custom plugin integration:** only the `tools` preset includes `tools/clang-tidy` and produces `build/tools/tools/clang-tidy/custom-style.so`; all lint invocations load that same artifact.
   * Format all CMake files according to `.cmake-format.json` (4-space indent, 110-column limit, lowercase commands, uppercase keywords, `dangle_parens: true`).

#### Verification Command(s) / Done Criteria
```bash
cmake --list-presets=all
cmake-format --check CMakeLists.txt cmake/toolchains/arm-none-eabi-stm32g431.cmake cmake/SolvoxCompilerWarnings.cmake
```
* **Done Criteria:** `cmake --list-presets` lists the complete matrix; every preset writes to `build/<presetName>` and emits compile commands.

---

### Step 3: Minimal STM32G431 Motion Image & Linker Script (`src/firmware/motion/`)

#### Objective & Rationale
Prove the `STM32G431CBT6`/`CBU6` cross-compilation pipeline, hardware memory map (**128 KiB Flash, 32 KiB SRAM**), link-time `SVX_MOTION_PLATFORM=stm32` seam, zero-heap linker enforcement, and strict §3 compiler flags before FreeRTOS and LL drivers arrive in Milestone 4.

#### Files / Artifacts to Create or Update
* `src/firmware/motion/CMakeLists.txt`
* `src/firmware/motion/linker/STM32G431CBTx_FLASH.ld`
* `src/firmware/motion/hal/concepts.hpp` and minimal `hal/stm32/` startup/link implementation
* `src/firmware/motion/hal/desktop/` minimal link-time desktop stub
* `src/firmware/motion/main.cpp`
* `src/firmware/motion/app/version.hpp` / `version.cpp` (pure C++20; no HAL/RTOS/POSIX/simulation includes)
* `src/firmware/motion/tests/` smoke tests

#### Key Technical Details & Constraints
1. **Linker Script (`STM32G431CBTx_FLASH.ld`) & Memory Budget:**
   * Declare exact `STM32G431CBT6`/`CBU6` regions:
     * `FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 128K` (`131072` bytes)
     * `RAM (rwx)  : ORIGIN = 0x20000000, LENGTH = 32K` (`32768` bytes; linear contiguous mapping of 16 KiB SRAM1 at `0x20000000` + 6 KiB SRAM2 at `0x20004000` + 10 KiB CCM SRAM at `0x20005800`—document in linker comments that DMA buffers in M4 must stay in SRAM1/SRAM2 if peripheral DMA cannot access CCM, or split `RAM`/`CCMRAM` in M4 as needed while keeping total SRAM strictly ≤ 32 KiB).
   * Place `.isr_vector` first at `0x08000000`, followed by `.text`, `.rodata`, `.ARM.extab`/`.ARM.exidx`, `.preinit_array`/`.init_array` (required for `constexpr`/static C++ constructors), `.data` (`AT > FLASH`), `.bss`, and top-of-SRAM initial MSP (`_estack = ORIGIN(RAM) + LENGTH(RAM)`).
   * **Zero-Heap Enforcement:** Do **not** define `_end`/`end` heap symbols or link `_sbrk`; optionally add `--Wl,--undefined=...` / post-link `arm-none-eabi-nm` check rejecting `malloc`, `free`, `_sbrk`, `_malloc_r`, `operator new`.
   * Expected M1 static footprint: **< 4 KiB Flash (< 3.5%)**, **< 1 KiB static SRAM (< 3.5%)**, **0 B heap**.
2. **Exact Compiler & Linker Flags (`docs/PROJECT_SPEC.md` §3 Domain A):**
   * Compile flags on `motion-stm32-debug` / `motion-stm32-release`:
     ```text
     -std=c++20 -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
     -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections
     -Wall -Wextra -Wconversion -Wdouble-promotion -Werror
     ```
   * Link flags:
     ```text
     -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
     -nostartfiles --specs=nano.specs -Wl,--gc-sections
     -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/solvox_stm32.map
     -Wl,--print-memory-usage -T ${CMAKE_CURRENT_SOURCE_DIR}/linker/STM32G431CBTx_FLASH.ld
     ```
   * Attach a post-build custom command invoking `arm-none-eabi-size --format=berkeley $<TARGET_FILE:solvox_stm32>` so every local and CI build prints `.text`, `.data`, `.bss`, `dec` totals.
3. **Strict Domain & `.clang-tidy` Compliance:**
   * Startup handler names (`Reset_Handler`, `NMI_Handler`, `HardFault_Handler`, `SystemInit`) match the motion `.clang-tidy` `FunctionIgnoredRegexp`.
   * All variable/member initializations across C++ files MUST use direct brace initialization (`int value{ 0 };`) to satisfy `custom-brace-initialization` in `.clang-tidy`.

#### Verification Command(s) / Done Criteria
```bash
cmake --preset motion-stm32-debug
cmake --build --preset motion-stm32-debug
arm-none-eabi-size build/motion-stm32-debug/src/firmware/motion/solvox_motion.elf
! arm-none-eabi-nm build/motion-stm32-debug/src/firmware/motion/solvox_motion.elf | grep -E ' (malloc|free|_sbrk|_Znwj|_Znaj)$'

cmake --preset motion-desktop-debug
cmake --build --preset motion-desktop-debug
ctest --preset motion-desktop-debug --output-on-failure
```
* **Done Criteria:** `solvox_motion.elf` links with zero warnings, fits the memory regions with zero heap symbols, the STM32 compile database contains no `hal/desktop`, `osal/desktop`, or simulation API entries, and motion desktop tests pass.

---

### Step 4: Unified `src/` Skeleton Targets & Headless Smoke Tests

#### Objective & Rationale
Populate minimal targets in the unified tree so the complete §5.1 matrix
configures and the M1 CI subsets pass. The skeleton must prove C++14 isolation
for `svx_cuda_core_cpuref`, independent motion/scanner desktop executables,
headless client tests, and a simulation app that only depends on shared APIs.

#### Files / Artifacts to Create or Update
* **SPI Protocol Contract Skeleton (full in M2):**
  * `src/firmware/shared/protocol/` (`svx::firmware::protocol` INTERFACE target + `tests/`)
* **Scanner + CUDA Core Skeletons (full in M5–M7):**
  * `src/firmware/scanner/cuda_core/` (`svx_cuda_core_cpuref`, strict C++14)
  * `cuda_core/include/cuda_core_api.h` C11/C++14/C++20 stub ABI
  * scanner `platform/{jetson,desktop}/`, `link/`, and `tests/`; Jetson/desktop selected solely by `SVX_SCANNER_PLATFORM`
* **Client API & Qt-Free Core Skeletons (full in M3 & M8):**
  * `src/shared/api/client/` (`svx::api::client`, OS/Qt/allocation-free INTERFACE target + tests)
  * `src/apps/client/{core,qt,qml,shaders,tests}/`; Qt discovery only inside the client target
* **SIL Skeletons (full in M4 & M7):**
  * `src/shared/api/simulation/` (`svx::api::simulation` INTERFACE target + tests)
  * `src/apps/simulation/` native `svx_simulation` headless world/process launcher + tests. It consumes the simulation API and launches binaries; it must not link or include their implementation trees.

#### Key Technical Details & Constraints
1. **Header Path Alignment with `.clang-tidy`:** Update `HeaderFilterRegex` to match only the unified `src/` prefixes; every first-party header lives under its owning module.
2. **`cuda_core` C++14 / `SYSTEM` Include Rule (`docs/PROJECT_SPEC.md` §6.6):**
   * `svx_cuda_core_cpuref` compiles with `CXX_STANDARD 14`.
   * C++20 scanner consumers include `cuda_core/include` as `SYSTEM`.
3. **Strict Decoupling Invariants:**
   * `src/apps/client/` and `src/shared/api/client/` never include firmware, CUDA, RealSense, SPI, GPIO, or simulator implementation headers.
   * `src/firmware/` never includes Qt headers.
   * `src/apps/simulation/` and `src/shared/api/simulation/` never include `firmware/` or `apps/client/`.

#### Verification Command(s) / Done Criteria
```bash
# Scanner Tier 1 host build & test
cmake --preset scanner-desktop-debug
cmake --build --preset scanner-desktop-debug
ctest --preset scanner-desktop-debug --output-on-failure

# Headless client API/core build & test
cmake --preset client-debug -DSVX_BUILD_TESTS=ON
cmake --build --preset client-debug
ctest --preset client-debug --output-on-failure

# Skeleton preset configuration & build checks
for preset in motion-stm32-release motion-desktop-debug simulation-debug; do
  cmake --preset "${preset}"
  cmake --build --preset "${preset}"
done
```
* **Done Criteria:** scanner desktop and client headless tests pass cleanly; motion and simulation skeletons configure/build independently.

---

### Step 5: Custom `clang-tidy` Plugin Verification & Repo-Wide Lint/Format Sweep

#### Objective & Rationale
Validate that `tools/clang-tidy/CMakeLists.txt` builds `custom-style.so` cleanly inside the DevContainer and that every C/C++ translation unit and header across all Milestone 1 presets passes `clang-format`, `cmake-format`, and `clang-tidy` (`WarningsAsErrors: "*"`, including `custom-brace-initialization`).

#### Files / Artifacts to Create or Update
* Any adjustments needed in Step 2–4 CMake/C++ files to achieve 0 warnings (or `cmake/run_clang_tidy.sh` helper script if desired for clean CI/developer invocation).

#### Key Technical Details & Constraints
1. **Plugin Loading (`custom-style.so`):**
   * Root `.clang-tidy` enables `custom-brace-initialization`. Build it exactly once with the dedicated `tools` preset and pass `--load=build/tools/tools/clang-tidy/custom-style.so` for every lint run, including ARM.
2. **ARM Cross-Target `clang-tidy` Flags:**
   * When linting `src/firmware/motion/hal/stm32/` against `-p build/motion-stm32-debug`, pass `--extra-arg=--sysroot=$(arm-none-eabi-gcc -print-sysroot)` and required `-isystem` arguments.
3. **Suppression Policy:**
   * Zero `// NOLINT` suppressions unless naming the exact check with a brief technical justification (as exemplified in `tools/clang-tidy/BraceInitializationCheck.cpp:91`).

#### Verification Command(s) / Done Criteria
```bash
# Formatting check
find src tools -type f \( -name '*.c' -o -name '*.cpp' -o -name '*.h' -o -name '*.hpp' -o -name '*.cu' -o -name '*.cuh' \) \
  -exec clang-format --dry-run --Werror {} +

# CMake formatting check
find . -path ./build -prune -o \( -name 'CMakeLists.txt' -o -name '*.cmake' \) -print \
  | xargs cmake-format --check

# clang-tidy across all M1 presets with custom-style.so loaded
PLUGIN="build/tools/tools/clang-tidy/custom-style.so"
ARM_SYSROOT="$(arm-none-eabi-gcc -print-sysroot)"

clang-tidy --load="${PLUGIN}" -p build/motion-desktop-debug \
  src/firmware/motion/app/*.cpp src/firmware/motion/tests/*.cpp

clang-tidy --load="${PLUGIN}" -p build/motion-stm32-debug --extra-arg="--sysroot=${ARM_SYSROOT}" \
  src/firmware/motion/main.cpp src/firmware/motion/hal/stm32/*.cpp

clang-tidy --load="${PLUGIN}" -p build/scanner-desktop-debug \
  src/firmware/scanner/*.cpp src/firmware/scanner/platform/desktop/*.cpp \
  src/firmware/scanner/tests/*.cpp

clang-tidy --load="${PLUGIN}" -p build/client-debug \
  src/apps/client/core/*.cpp src/apps/client/tests/*.cpp src/shared/api/client/tests/*.cpp
```
* **Done Criteria:** Zero formatting diffs and zero `clang-tidy` warnings across all presets with `custom-style.so` loaded.

---

### Step 6: GitHub Actions CI Workflow (`.github/workflows/ci.yml`) & Negative Gate Verification

#### Objective & Rationale
Enforce all Milestone 1 quality, architecture-boundary, memory-budget, and formatting invariants automatically on every Pull Request to `develop` and `main`, running inside the exact `.devcontainer/` environment alongside `.github/workflows/branch-policy.yml`. Perform and document a one-time negative verification proving that both formatting errors and `-Werror` compiler warnings reliably break CI.

#### Files / Artifacts to Create or Update
* `.github/workflows/ci.yml`

#### Key Technical Details & Constraints
1. **Triggers, Permissions & Coexistence with `branch-policy.yml`:**
   * Trigger on `pull_request` targeting `branches: [develop, main]` and `push` to `branches: [develop]` (with `concurrency` group cancelling stale runs on rapid PR pushes).
   * Minimal permissions: `contents: read` (and `packages: read`/`write` only if caching the built DevContainer image in GHCR; alternatively build `.devcontainer/Dockerfile` with `docker/build-push-action` + GitHub Actions cache `type=gha`).
   * Keep `.github/workflows/branch-policy.yml` untouched (`enforce-release-to-main` continues to guard PRs into `main`).
2. **Required CI Jobs / Steps Inside the DevContainer Image:**
   * **`toolchain-and-gates` (or unified containerized job):**
     1. **Toolchain Version Parity Banner (Exit Criterion 1):** Print `cmake --version`, `ninja --version`, `g++-11 --version`, `arm-none-eabi-g++ --version`, `clang-format --version`, and `clang-tidy --version` in the CI log and assert `clang-format` / `clang-tidy` match the pinned LLVM version.
     2. **`clang-format` Gate:** `clang-format --dry-run --Werror` over all tracked `.c`, `.cpp`, `.h`, `.hpp`, `.cu`, `.cuh` files (`git ls-files '*.c' '*.cpp' '*.h' '*.hpp' '*.cu' '*.cuh' | xargs -r clang-format --dry-run --Werror`).
     3. **`cmake-format` Gate:** `git ls-files 'CMakeLists.txt' '**/CMakeLists.txt' '*.cmake' | xargs -r cmake-format --check`.
     4. **Decoupling & SIL Grep Gates (`docs/PROJECT_SPEC.md` §6):** Fail immediately if any verbatim forbidden pattern matches:
        ```bash
         ! grep -rEn '#include .*(cuda_core|librealsense2|spidev|gpiod|firmware/)' src/apps/client/ src/shared/api/client/
         ! grep -rEn '#include <Q' src/firmware/
         ! grep -rEn 'api/simulation|hal/desktop|osal/desktop' \
             src/firmware/motion/app \
             src/firmware/motion/hal/concepts.hpp \
             src/firmware/motion/hal/stm32 \
             src/firmware/motion/osal/concepts.hpp \
             src/firmware/motion/osal/stm32 \
             src/firmware/scanner/platform/jetson \
             src/apps/client/
         ! grep -rEn '#include .*(firmware/|apps/client/)' src/apps/simulation/ src/shared/api/simulation/
        ```
   * **`tools`:** Build the shared clang-tidy plugin once.
   * **`motion`:** Build/test `motion-desktop-debug`; build `motion-stm32-debug` with size and zero-heap checks; configure/build both release presets as required.
   * **`scanner`:** Build/test `scanner-desktop-debug`; compile-check the Jetson platform in later container stages without compiling desktop code.
   * **`client`:** Verify the headless API/core subset of `client-debug` with no Qt packages, then later run Qt-enabled checks.
   * **`simulation`:** Build/test `simulation-debug`, proving it launches independent motion/scanner binaries.
3. **Mandatory One-Time Negative CI Verification Procedure (Exit Criterion 2):**
   * Following `.github/skills/solvox-gitflow/SKILL.md` on the PR into `develop`:
     1. **Negative Test A (Formatting):** Commit a deliberate formatting violation in `src/firmware/motion/app/version.cpp`, push, and record the failed format job.
     2. **Negative Test B (`-Werror` Compiler Warning):** Fix formatting, introduce a warning in the same source, and record the failed compile job.
     3. **Clean Revert:** Revert the deliberate warning commit, push, verify all `ci.yml` jobs pass green on the PR targeting `develop`, and document both negative-test run links in the PR body.

#### Verification Command(s) / Done Criteria
```bash
gh pr checks <PR_NUMBER>
```
* **Done Criteria:** CI is green; logs show matching tool versions, `motion-stm32-debug` size output, shared-plugin reuse, headless client tests, and both negative failure runs.

---

### Step 7: Jetson Nano P3449 DevKit QSPI NOR Flash & ≥ 10 NVMe Cold-Boot Verification

#### Objective & Rationale
Prove end-to-end standalone boot reliability of the microSD-defective Solvox `P3448-0000` compute module on the stock **P3449 DevKit** carrier—starting from a clean `USB0` Force Recovery QSPI NOR flash of stock L4T R32.7.6 through **≥ 10 consecutive full power-off cold boots** into the NVMe rootfs (`nvme0n1p1`)—capturing complete `ttyS0` early bootloader logs and closing the Milestone 1 items in `docs/jetson_bringup.md` §4.

#### Files / Artifacts to Create or Update
* `docs/jetson_bringup.md` (update §1/§2/§3 notes if refined, add Milestone 1 QSPI flash + 10-boot verification summary table/log excerpt, and check off `[x]` the two Milestone 1 items in §4)
* Optional log archive or summary attachment referenced in the PR / `docs/logs/m1_p3449_qspi_nvme_coldboots.log` (sanitized of any host usernames/secrets if committed, or attached as a PR artifact with summary digests in `docs/jetson_bringup.md`)

#### Key Technical Details & Constraints
1. **Hardware Testbed Configuration:**
   * Compute module: `P3448-0000` (`BoardID=3448`, `SKU=0x0`, `A02` rev, defective microSD slot—leave microSD slot empty).
   * Carrier: Stock NVIDIA **P3449 Jetson Nano DevKit** (B01/A02 carrier) powered via 5 V barrel jack (J25, ≥ 4 A supply with J48 jumper set for DC barrel input).
   * Storage: Samsung 960 EVO 250 GB M.2 NVMe SSD connected via the DevKit M.2 Key E → Key M riser (pre-populated with L4T R32.7.6 `ext4` rootfs on `/dev/nvme0n1p1` and `/boot/extlinux/extlinux.conf` containing `APPEND ${cbootargs} root=/dev/nvme0n1p1 rw rootwait rootfstype=ext4 console=ttyS0,115200n8`). *(Remove `quiet` from `extlinux.conf` during testing if full kernel boot console output on `ttyS0` is desired.)*
   * Serial Console: 3.3 V USB-UART adapter wired to J44 / J50 (`UART2` / `ttyS0`, `115200 8N1`, hardware flow control **off**) recording continuously on the host (`picocom -b 115200 --logfile m1_ttys0.log /dev/ttyUSB0` or `tio`).
2. **Phase 7A — Clean QSPI NOR Flash via `USB0` Force Recovery:**
   * Short `FC_REC` (`FORCE_RECOVERY*`) to `GND` on the P3449 button header (J50 / J40), connect `USB0` (J28 Micro-USB) to the x86_64 Linux host, apply 5 V DC power, and verify RCM enumeration via `lsusb -d 0955:7f21` (`NVIDIA Corp. APX`).
   * From the stock L4T R32.7.6 `Linux_for_Tegra/` BSP directory on the host, execute a clean QSPI NOR (`mx25u3235f`, 4 MiB) bootloader flash:
     ```bash
     sudo ./flash.sh jetson-nano-qspi internal
     ```
   * Capture both the host `flash.sh` completion transcript (`Flash complete (SUCCESS)`) and the simultaneous `ttyS0` TegraBoot/applet output.
3. **Phase 7B — ≥ 10 Consecutive Cold Boots from QSPI U-Boot → NVMe:**
   * Disconnect `USB0` host cable (or leave disconnected after removing `FC_REC` jumper) so the system boots standalone.
   * Perform **at least 10 consecutive cold-boot cycles**:
     * On each cycle `i ∈ {1..10}`: run `sudo poweroff` from Linux, cut 5 V DC power completely for ≥ 10 seconds until carrier LEDs fully extinguish, re-apply 5 V DC power, and log the entire `ttyS0` stream from first TegraBoot byte to Linux login prompt.
   * On every single boot (`10/10`), verify the `ttyS0` log contains:
     * `Tegra210 (P3450-0000)` / `CBoot` banner;
     * `U-Boot 2020.04-...` banner (`nvidia-l4t-bootloader 32.7.6`);
     * `Scanning nvme 0:1...` → `Found /boot/extlinux/extlinux.conf`;
     * Kernel `4.9.337` boot completing to userspace with `findmnt -n -o SOURCE /` == `/dev/nvme0n1p1`.
   * Check PCIe / NVMe health on boot #1 and boot #10 (`dmesg | grep -iE 'pcie|aer|nvme'`, `sudo lspci -vv -s 00:01.0` or active root port, `sudo nvme smart-log /dev/nvme0`):
     * Confirm **0 uncorrected PCIe AER errors** and **0 NVMe I/O or filesystem errors** across all ≥ 10 cold boots.
     * Per `docs/PROJECT_SPEC.md` §7 Milestone 1 Exit Criterion 5, `Gen2 x1` negotiation with corrected AER errors on the P3449 20 cm Key A+E riser is expected and explicitly accepted provided **uncorrected errors == 0**. Direct-slot `Gen2 x4` with 0 corrected/0 uncorrected AER errors is already verified on Turing Pi 2 (`docs/jetson_bringup.md` §3) and is **not** repeated in Milestone 1.
4. **Phase 7C — Update `docs/jetson_bringup.md`:**
   * Add a concise **Milestone 1 Verification Results (P3449 DevKit)** subsection recording: date, L4T version (`R32.7.6`), exact `flash.sh` invocation, `U-Boot` version string, cold-boot pass ratio (`≥ 10/10`), average power-on-to-login boot time, PCIe link width/speed + AER uncorrected count (`0`), and representative `ttyS0` boot transcript markers.
   * Update `docs/jetson_bringup.md` §4 ("Open Verification Items"):
     * `[x]` Clean QSPI NOR flash via `USB0` Force Recovery (`flash.sh` / `l4t_initrd_flash` / `meta-tegra` `tegraflash`) (Milestone 1, P3449 DevKit).
     * `[x]` Repeated cold-boot verification on P3449 DevKit including full `ttyS0` bootloader log capture (note that custom-carrier direct M.2 repeated cold-boot + extended soak remains tracked for Milestone 10—keep the M10 follow-up explicitly noted so M10 scope is not lost!).
     * Leave `[ ]` Yocto Kirkstone + `meta-tegra` NVMe boot verification open for Milestone 9.

#### Verification Command(s) / Done Criteria
```bash
# On Jetson after each cold boot (1..10):
uname -r                                           # Expect 4.9.337-tegra
findmnt -n -o SOURCE,FSTYPE /                      # Expect /dev/nvme0n1p1 ext4
dmesg | grep -iE 'aer.*uncorrected|nvme.*error'    # Expect empty (0 uncorrected / I/O errors)

# On host log file after 10 cold boots:
grep -c "Scanning nvme 0:1" m1_ttys0.log           # Expect >= 10
grep -c "Ubuntu 18.04" m1_ttys0.log                # Expect >= 10 (or login banner count >= 10)
```
* **Done Criteria:** Clean `USB0` RCM QSPI flash succeeded; ≥ 10 consecutive cold boots booted unattended from QSPI U-Boot → NVMe with 0 uncorrected AER errors; full `ttyS0` log captured; `docs/jetson_bringup.md` §4 updated.

---

### Step 8: DevContainer Build & Verification Skill (`.github/skills/solvox-devcontainer/SKILL.md`)

#### Objective & Rationale
Once the DevContainer image, `CMakePresets.json`, skeleton targets, `custom-style.so` `clang-tidy` invocations, ARM size/`nm` checks, and decoupling grep gates are finalized and verified in Steps 1–6, codify the exact tested workflow into a repository-local Copilot Agent Skill so agents and developers invoke the container consistently in Milestones 2–11.

#### Files / Artifacts to Create or Update
* `.github/skills/solvox-devcontainer/SKILL.md`

#### Key Technical Details & Constraints
1. Document the exact verified `docker build` command and `docker run --rm -u $(id -u):$(id -g)` invocation, including the workspace mount and any required working-directory, host-user, or environment flags for `solvox-devcontainer:m1`.
2. List configure, build, and `ctest` commands for the applicable M1 presets, using the root matrix rather than ad-hoc cache flags.
3. Include ARM size and zero-heap checks for `motion-stm32-debug`.
4. Include exact `clang-format`, `cmake-format`, and `clang-tidy --load=build/tools/tools/clang-tidy/custom-style.so` commands, including ARM `--sysroot`/`-isystem` arguments for `motion-stm32-debug`.
5. Include the verbatim architectural decoupling and SIL grep gates from `.github/copilot-instructions.md` §5.
6. Follow the repository skill structure demonstrated by `.github/skills/solvox-gitflow/SKILL.md`, including YAML front matter and task-oriented, copy-pasteable command sections.

#### Verification Command(s) / Done Criteria
```bash
test -f .github/skills/solvox-devcontainer/SKILL.md
```
* **Done Criteria:** The skill file exists under `.github/skills/`, follows the `solvox-gitflow` repository skill structure, and every documented command is verified against the `solvox-devcontainer:m1` image.

---

## 3. Dependency & Parallelization Map

### 3.1 Execution Graph

```text
Track A: Software, Build System & CI (Host / Cloud — Zero Solvox Hardware Needed)
=================================================================================
  [Step 1: .devcontainer/ Dockerfile & Pinned Toolchains]
                             |
                             v
  [Step 2: Root CMake + ARM Toolchain + Orthogonal CMakePresets Matrix]
                /                                    \
               v                                      v
  [Step 3: STM32G431 Motion              [Step 4: Protocol, Scanner, Client
   Skeleton, 128K/32K Linker               & Simulation Skeletons/Tests]
                \                                    /
                 \                                  /
                  v                                v
  [Step 5: custom-style.so clang-tidy + clang-format + cmake-format Sweep]
                             |
                             v
  [Step 6: .github/workflows/ci.yml + 2 Negative Failure Runs + Green PR]
                             |
                             v
  [Step 8: Repository-Local DevContainer Build & Verification Skill]
                             \
                              \
Track B: Hardware Bring-Up     \
==============================  \
  [Step 7: P3449 DevKit USB0     \
   QSPI Flash + >=10 NVMe Cold    +---> [Milestone 1 Complete on `develop`]
   Boots + ttyS0 Logs +
   docs/jetson_bringup.md §4]
```

### 3.2 Sequential vs. Parallel Scheduling Rules

| Workstream / Step | Prerequisites | Parallelizable With | Recommended PR Slicing (`develop`) |
| :--- | :--- | :--- | :--- |
| **Step 1** (`.devcontainer/`) | None | **Step 7** (Hardware) | PR 1 (`feat(build): add devcontainer, CMakePresets, skeletons, and CI`) or split PR 1a (`.devcontainer/`) → PR 1b (CMake + skeletons + `ci.yml`) |
| **Step 2** (`CMakePresets.json` & root CMake) | Step 1 (for pinned compiler/LLVM paths) | **Step 7** (Hardware) | Sequential after Step 1 |
| **Step 3** (`src/firmware/motion/` bare-metal & desktop test) | Step 2 | **Step 4** and **Step 7** | Disjoint `src/firmware/motion/` work |
| **Step 4** (`src/firmware/shared`, `scanner`, `apps`, shared API skeletons) | Step 2 | **Step 3** and **Step 7** | Concurrent with Step 3 |
| **Step 5** (`custom-style.so` `clang-tidy` & format sweep) | Steps 1, 3, 4 | **Step 7** (Hardware) | Runs across combined Step 3 + Step 4 tree |
| **Step 6** (`ci.yml` + negative tests) | Steps 1–5 | **Step 7** (Hardware) | Executes on the PR into `develop` alongside `branch-policy.yml` |
| **Step 7** (P3449 DevKit QSPI → NVMe ≥ 10 cold boots) | Stock L4T R32.7.6 host + P3449 DevKit (**no software dependency on Steps 1–6**) | **Steps 1–6** (100% independent from Day 1) | Dedicated PR (`docs(jetson): record M1 P3449 QSPI flash and 10x NVMe cold-boot verification`) or included in the closing M1 PR |
| **Step 8** (`solvox-devcontainer` skill) | Steps 1–6 | **Step 7** (Hardware) | Final Step; codify only commands already verified inside `solvox-devcontainer:m1` |

---

## 4. Exit Criteria Traceability Matrix

A milestone closes only when **every** exit criterion from `docs/PROJECT_SPEC.md` §7 is proven by a named CI job, `ctest` run, or recorded hardware measurement in the closing PR(s).

| # | Milestone 1 Exit Criterion (`docs/PROJECT_SPEC.md` §7) | Implementing Step(s) | Automated Check / Measurement | Required Evidence in Closing PR(s) |
| :-: | :--- | :--- | :--- | :--- |
| **1** | Required presets configure/build in the DevContainer and CI, and format/tidy versions match. | **Steps 1–6** | Container build + `tools`, `motion`, `scanner`, `client`, and `simulation` jobs. | Matching tool versions and all selected matrix presets green. |
| **2** | `ci.yml` is green on a PR into `develop` next to `branch-policy.yml`. A deliberately misformatted file and a deliberate `-Werror` warning each fail CI (checked once, noted in the PR). | **Step 5, Step 6** | `.github/workflows/ci.yml` status checks on PR → `develop`; 2 temporary negative-test commits pushed and reverted prior to merge. | Green `ci.yml` PR checks + explicit links/run IDs in the PR description to (a) the failed `clang-format --dry-run --Werror` CI run and (b) the failed `-Werror` compile CI run. |
| **3** | `motion-stm32-debug` links a minimal 128 KiB/32 KiB image and reports size. | **Steps 2, 3, 6** | Build + ARM size + zero-heap symbol check. | Size within limits and 0 heap symbols. |
| **4** | `client-debug` headless API/core tests pass with no Qt SDK. | **Steps 1, 2, 4, 6** | `cmake --build --preset client-debug && ctest --preset client-debug` on the base image with Qt disabled. | Green Qt-free client job. |
| **5** | P3449 DevKit: clean QSPI NOR flash of stock L4T R32.7.6 via `USB0` Force Recovery, then U-Boot distro-boot from NVMe (`Scanning nvme 0:1`) for ≥ 10 consecutive cold boots, with full `ttyS0` logs captured and open items ticked off in `docs/jetson_bringup.md` §4 (0 uncorrected AER errors on DevKit riser; Turing Pi 2 Gen2 x4 not repeated). | **Step 7** | `sudo ./flash.sh jetson-nano-qspi internal` over `USB0` RCM + ≥ 10 power-cut cold boots logged on `ttyS0` (`115200 8N1`) + `dmesg` AER check (`0` uncorrected errors). | Updated `docs/jetson_bringup.md` (§4 M1 checkboxes marked `[x]` + summary table) and captured `ttyS0` cold-boot log artifact / transcript attached or linked in the PR. |

---

## 5. Risks, Assumptions & Mitigations

1. **LLVM/Clang Package Skew Breaking `tools/clang-tidy/CMakeLists.txt`:**
   * *Risk:* Ubuntu default `clang-tidy` meta-packages sometimes point `/usr/bin/clang-tidy` to one LLVM major version while `llvm-dev` points `/usr/bin/llvm-config` to another, causing `tools/clang-tidy/CMakeLists.txt` to abort with `"No matching LLVM/Clang development toolchain found"`.
   * *Mitigation:* Install a single explicit versioned LLVM suite (`clang-19`, `clang-format-19`, `clang-tidy-19`, `llvm-19-dev`, `libclang-19-dev`, `libclang-cpp19-dev`) and set `ENV CLANG_TOOLCHAIN_BIN_DIR=/usr/lib/llvm-19/bin` plus matching `/usr/bin` alternatives in `.devcontainer/Dockerfile`.
2. **ARM Cross-Target `clang-tidy` Header Lookup (`<cstdint>` / `<type_traits>`):**
   * *Risk:* Host `clang-tidy` analyzing `build/motion-stm32-debug/compile_commands.json` may miss ARM Newlib C++ headers if only `--sysroot` is supplied.
   * *Mitigation:* Query `arm-none-eabi-g++ -E -x c++ - -v < /dev/null` during Step 5 and pass exact `-isystem` / `--sysroot` flags to the `motion-stm32-debug` lint invocation.
3. **GitHub Actions Build Time for `.devcontainer/Dockerfile`:**
   * *Risk:* Rebuilding the DevContainer from scratch on every PR adds 2–4 minutes of `apt-get` overhead.
   * *Mitigation:* Use `docker/build-push-action` with GitHub Actions layer caching (`cache-from: type=gha`, `cache-to: type=gha,mode=max`) keyed on `hashFiles('.devcontainer/Dockerfile')`, keeping warm PR runs under ~60–90 seconds.
4. **P3449 DevKit 5 V Barrel Supply Brownout During NVMe Spin-Up:**
   * *Risk:* Powering the P3449 DevKit via `USB0` Micro-USB instead of the J25 5 V DC barrel jack can brown out during NVMe PCIe initialization and cause spurious cold-boot resets.
   * *Mitigation:* Power the P3449 DevKit exclusively via a regulated 5 V / ≥ 4 A barrel supply (J48 jumper installed); disconnect or isolate `USB0` host power after the Force Recovery QSPI flash completes before starting the 10× cold-boot sequence.