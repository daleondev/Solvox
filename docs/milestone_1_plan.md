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
2. **Unified Preset & Platform-Seam Build Graph (`CMakePresets.json` + Root CMake):** Declaration of all 13 presets from `docs/PROJECT_SPEC.md` §5 with `"binaryDir": "${sourceDir}/build/${presetName}"`, `CMAKE_EXPORT_COMPILE_COMMANDS=ON`, compile-time platform seams (`SVX_STM32_PLATFORM=stm32|sim`, `SVX_SCANNER_PLATFORM=jetson|sim`, `SVX_CUDA_BACKEND=cpu_ref|cuda`), strict Qt isolation (`find_package(Qt6)` confined exclusively to `desktop-debug` / `desktop-release`), and minimal skeleton targets for modules implemented in later milestones.
3. **STM32G431 Bare-Metal Baseline (`firmware/stm32/`):** Minimal Cortex-M4F startup, linker script enforcing the **128 KiB Flash / 32 KiB SRAM** hardware budget (`STM32G431CBT6`/`CBU6`), zero-heap linker discipline, and full §3 `-Werror` compiler flags.
4. **Automated PR Gatekeeping (`.github/workflows/ci.yml`):** Automated formatting, `clang-tidy` (including `custom-style.so`), host unit tests, ARM cross-compile + size reporting, Qt-free `desktop-host-test` execution, architectural decoupling/SIL grep gates, and one-time negative CI verification proving both formatting and `-Werror` violations fail the pipeline.
5. **Standalone Jetson Nano Hardware Boot Baseline (P3449 DevKit):** Clean QSPI NOR flash of stock L4T R32.7.6 via `USB0` Force Recovery on the microSD-defective `P3448-0000` module, followed by **≥ 10 consecutive cold boots** via U-Boot distro-boot to M.2 NVMe (`Scanning nvme 0:1`) with full `ttyS0` logs captured and recorded in `docs/jetson_bringup.md` §4.

### 1.2 Current Repository Baseline & Dependencies
* **Upstream Milestone Dependencies:** None. Milestone 1 is the root of the §7 dependency graph and unblocks Milestone 2 (SPI protocol), Milestone 3 (`desktop_api` TCP contract), and Milestone 5 (`cuda_core_api.h` C-ABI).
* **Already Present in Repository:**
  * Formatting & lint configs: `.clang-format`, root `.clang-tidy`, nested domain overrides (`firmware/stm32/.clang-tidy`, `firmware/stm32/src/{hal_stm32,hal_sim,osal}/.clang-tidy`, `firmware/stm32/tests/.clang-tidy`, `firmware/jetson/{cuda_core,tests}/.clang-tidy`, `shared/desktop_api/tests/.clang-tidy`, `apps/desktop_client/{src/qt,tests}/.clang-tidy`), and `.cmake-format.json`.
  * Custom `clang-tidy` plugin sources: `tools/clang-tidy/CMakeLists.txt` and `tools/clang-tidy/BraceInitializationCheck.cpp` (`custom-brace-initialization` registered in module `custom-style`).
  * Release branch policy workflow: `.github/workflows/branch-policy.yml` (`enforce-release-to-main` on PRs targeting `main`).
  * Governance & specs: `docs/PROJECT_SPEC.md`, `docs/jetson_bringup.md`, `.github/copilot-instructions.md`, `.github/skills/solvox-gitflow/SKILL.md`, and `.github/agents/*.agent.md`.

### 1.3 Explicitly Out of Scope (Deferred to M2–M11)
* **M2:** `docs/protocol_spec.md` and real Jetson ↔ STM32 SPI framing, CRC-16-CCITT, and message codecs in `firmware/shared/protocol/`.
* **M3:** `docs/desktop_api_spec.md` and real PC ↔ Jetson TCP framing, CRC-32C, auth, and mesh codecs in `shared/desktop_api/`.
* **M4:** FreeRTOS kernel integration (`src/osal/`), STM32 LL peripheral drivers (`src/hal_stm32/`), S-curve motion planner (`src/app/`), POSIX SIL (`src/hal_sim/`, `shared/sim_api/`), and `stm32-sim` CI job.
* **M5 & M6:** `cuda_core_api.h` session C-ABI, Tier 2 CUDA 10.2 / GCC 8 Docker container & `jetson-cuda-build` CI job, `.cu` TSDF/ICP/Marching Cubes kernels, and desktop GPU `jetson-cuda-sim` validation.
* **M7:** Embree 4 virtual world (`sim/`), `librealsense2`/`libgpiod` v1 `scanner_app` implementation, `desktop_link` TCP server, and `sim-host-test` / `sil` CI jobs.
* **M8:** Qt 6 Quick / Quick 3D desktop UI (`apps/desktop_client/src/qt/`, `qml/`, `shaders/`), `tools/mock_device/`, and Qt SDK CI workflows.
* **M9:** Yocto Kirkstone + `meta-tegra` `meta-solvox` BSP layer, USB0 ConfigFS Ethernet gadget, and Tier 3 on-device RAM/GPU tests.
* **M10 & M11:** Custom 4-layer KiCad carrier PCB (`hardware/`), direct `PCIE0` Gen2 x4 re-verification on the custom carrier (already baseline-proven on Turing Pi 2 in `docs/jetson_bringup.md` §3—**not repeated in M1**), mechanical rig, calibration, and `v1.0.0` release packaging.

### 1.4 Living Architecture & Spec Impact Classification (`docs/PROJECT_SPEC.md` §8)
* **Classification:** All Milestone 1 deliverables are **foundational tooling and module-internal skeleton scaffolding** implementing `docs/PROJECT_SPEC.md` §3, §5, §6, and §7 as written, plus hardware verification check-offs in `docs/jetson_bringup.md` §4.
* **Cross-Module Contracts Affected:** None (`PROTOCOL_VERSION`, `API_VERSION_MAJOR.MINOR`, `sim_api`, `svx_*` C-ABI, and PCB revision numbers are untouched). No `docs/PROJECT_SPEC.md` §8.4 change-log entry is required unless implementation uncovers a necessary change to preset names, compiler flags, or memory budgets (in which case §8.3 requires updating `docs/PROJECT_SPEC.md` and §8.4 in the same PR).

---

## 2. Ordered Step-by-Step Breakdown

### Step 1: Reproducible DevContainer & Pinned CI Toolchain Image (`.devcontainer/`)

#### Objective & Rationale
Establish a single, version-pinned Linux container image used identically by local developers (VS Code DevContainers) and GitHub Actions CI (`ci.yml`). This eliminates host-drift bugs across GCC, `arm-none-eabi-gcc`, `clang-format`, `clang-tidy`, and LLVM/Clang plugin ABI boundaries, and guarantees that the CI runner does **not** have a Qt SDK installed (required to prove `desktop-host-test` is headless and Qt-free).

#### Files / Artifacts to Create or Update
* `.devcontainer/Dockerfile`
* `.devcontainer/devcontainer.json`

#### Key Technical Details & Constraints
1. **Base OS & Core Build Tooling:**
   * Base image: Ubuntu `22.04` or `24.04` LTS pinned by tag/digest (`DEBIAN_FRONTEND=noninteractive`).
   * Host compiler: **GCC 11 / G++ 11** (`gcc-11`, `g++-11`, set via `update-alternatives` or explicit `CC=gcc-11` / `CXX=g++-11` so `jetson-host-test`, `stm32-host-test`, and `desktop-host-test` compile under GCC 11 as specified in §3/§5).
   * Build & test tools: `cmake` (≥ 3.25 for `CMakePresets.json` v6), `ninja-build`, `git`, `python3`, `python3-pip` / `cmakelang` (`cmake-format` matching `.cmake-format.json`), `pkg-config`, and `ca-certificates`.
   * Unit test framework: `libgtest-dev` and `libgmock-dev` (or a pre-built system install of GoogleTest/GoogleMock ≥ 1.12 so `find_package(GTest CONFIG REQUIRED)` / `find_package(GTest REQUIRED)` works offline inside CI without `FetchContent` network fetches).
2. **ARM Bare-Metal Toolchain (`firmware/stm32`):**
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
   * Do **not** install `qt6-base-dev`, `qt6-declarative-dev`, or CUDA packages in `.devcontainer/Dockerfile`. This guarantees `desktop-host-test` runs in a clean Qt-free environment (Exit Criterion 4) and keeps the CI container lightweight.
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

### Step 2: Root CMake Build Graph, ARM Toolchain File & All §5 `CMakePresets.json` Presets

#### Objective & Rationale
Declare the complete monorepo CMake preset contract (`docs/PROJECT_SPEC.md` §5 & §6) up front so every tool, agent, and CI job uses standardized build directories, compile-command databases, and compile-time platform seams without ad-hoc `-D` invocations or cross-domain leakage.

#### Files / Artifacts to Create or Update
* `CMakePresets.json`
* `CMakeLists.txt` (repository root)
* `cmake/toolchains/arm-none-eabi-stm32g431.cmake`
* `cmake/SolvoxCompilerWarnings.cmake` (shared warning/standard helper)

#### Key Technical Details & Constraints
1. **All 13 Required `configurePresets` (plus matching `buildPresets` and `testPresets`):**
   * Declare a hidden base preset (`"name": "base"`, `"hidden": true`, `"generator": "Ninja"`, `"binaryDir": "${sourceDir}/build/${presetName}"`, `"cacheVariables": { "CMAKE_EXPORT_COMPILE_COMMANDS": "ON" }`).
   * Declare all 13 presets from `docs/PROJECT_SPEC.md` §5:

   | Preset Name | Compiler / Toolchain | Key Cache Variables & Platform Seams | M1 Role |
   | :--- | :--- | :--- | :--- |
   | `stm32-debug` | `arm-none-eabi-stm32g431.cmake` | `CMAKE_BUILD_TYPE=Debug`, `SVX_TARGET_GROUP=stm32`, `SVX_STM32_PLATFORM=stm32` | **CI build + size gate** |
   | `stm32-release` | `arm-none-eabi-stm32g431.cmake` | `CMAKE_BUILD_TYPE=Release`, `SVX_TARGET_GROUP=stm32`, `SVX_STM32_PLATFORM=stm32` | Configure/build check |
   | `stm32-host-test` | Host `gcc-11` / `g++-11` | `CMAKE_BUILD_TYPE=Debug`, `SVX_TARGET_GROUP=stm32-host-test`, `SVX_BUILD_CLANG_TIDY_PLUGIN=ON` | **CI build + `ctest` + `clang-tidy`** |
   | `stm32-sim` | Host `gcc-11` / `g++-11` | `CMAKE_BUILD_TYPE=Debug`, `SVX_TARGET_GROUP=stm32-sim`, `SVX_STM32_PLATFORM=sim` | Skeleton configure/build (full in M4) |
   | `jetson-host-test` | Host `gcc-11` / `g++-11` | `CMAKE_BUILD_TYPE=Debug`, `SVX_TARGET_GROUP=jetson-host-test`, `SVX_SCANNER_PLATFORM=jetson`, `SVX_CUDA_BACKEND=cpu_ref`, `SVX_BUILD_CLANG_TIDY_PLUGIN=ON` | **CI build + `ctest` + `clang-tidy`** |
   | `jetson-cuda-build` | CUDA 10.2 `nvcc` + `gcc-8`/`g++-8` | `CMAKE_BUILD_TYPE=Release`, `SVX_TARGET_GROUP=jetson-cuda-build`, `CMAKE_CUDA_STANDARD=14`, `CMAKE_CUDA_ARCHITECTURES=53`, `SVX_CUDA_BACKEND=cuda` | Tier 2 Docker preset (CI in M5) |
   | `sim-host-test` | Host `gcc-11` / `g++-11` | `CMAKE_BUILD_TYPE=Debug`, `SVX_TARGET_GROUP=sim-host-test`, `SVX_BUILD_CLANG_TIDY_PLUGIN=ON` | Skeleton configure/build (full in M4/M7) |
   | `sil` | Host `gcc-11` / `g++-11` | `CMAKE_BUILD_TYPE=Debug`, `SVX_TARGET_GROUP=sil`, `SVX_STM32_PLATFORM=sim`, `SVX_SCANNER_PLATFORM=sim`, `SVX_CUDA_BACKEND=cpu_ref`, `SVX_SIM_GUI=OFF` | Skeleton configure/build (full in M7) |
   | `jetson-cuda-sim` | Host GCC + Desktop CUDA 11.8–12.x | `CMAKE_BUILD_TYPE=RelWithDebInfo`, `SVX_TARGET_GROUP=jetson-cuda-sim`, `SVX_SCANNER_PLATFORM=sim`, `SVX_CUDA_BACKEND=cuda`, `CMAKE_CUDA_STANDARD=14`, `CMAKE_CUDA_EXTENSIONS=OFF`, `CMAKE_CUDA_ARCHITECTURES=53-virtual` | Manual desktop GPU SIL preset (M6; reject `CMAKE_CUDA_COMPILER_VERSION >= 13.0`) |
   | `sim-gui` | Host `gcc-11` / `g++-11` | `CMAKE_BUILD_TYPE=RelWithDebInfo`, `SVX_TARGET_GROUP=sim-gui`, `SVX_SIM_GUI=ON` | Manual GUI preset (M7) |
   | `desktop-host-test` | Host `gcc-11` / `g++-11` | `CMAKE_BUILD_TYPE=Debug`, `SVX_TARGET_GROUP=desktop-host-test`, `SVX_BUILD_DESKTOP_QT=OFF`, `SVX_BUILD_CLANG_TIDY_PLUGIN=ON` | **CI build + `ctest` + `clang-tidy` (Qt-free)** |
   | `desktop-debug` | Host C++20 + Qt ≥ 6.5 (`SVX_QT6_PREFIX`) | `CMAKE_BUILD_TYPE=Debug`, `SVX_TARGET_GROUP=desktop`, `SVX_BUILD_DESKTOP_QT=ON` | Manual / Qt preset (M8) |
   | `desktop-release` | Host C++20 + Qt ≥ 6.5 (`SVX_QT6_PREFIX`) | `CMAKE_BUILD_TYPE=Release`, `SVX_TARGET_GROUP=desktop`, `SVX_BUILD_DESKTOP_QT=ON` | Manual / Qt preset (M8) |

2. **Platform-Seam & Branch Isolation Rules:**
   * Validate `SVX_STM32_PLATFORM` ∈ `{stm32, sim}` and `SVX_SCANNER_PLATFORM` ∈ `{jetson, sim}` with `message(FATAL_ERROR ...)` on invalid values.
   * **Qt Isolation Rule:** `find_package(Qt6 ...)` MUST only execute inside `if(SVX_BUILD_DESKTOP_QT)` (enabled exclusively by `desktop-debug` and `desktop-release`, using `SVX_QT6_PREFIX` appended to `CMAKE_PREFIX_PATH` if provided). `desktop-host-test` sets `SVX_BUILD_DESKTOP_QT=OFF` and never probes for Qt.
   * **SIL Isolation Rule:** `stm32-debug` and `stm32-release` MUST never call `add_subdirectory` on `shared/sim_api`, `sim/`, or `firmware/stm32/src/hal_sim`. Similarly, `SVX_SCANNER_PLATFORM=jetson` MUST never compile `firmware/jetson/scanner_app/src/platform/sim` or `shared/sim_api`.
   * **Custom `clang-tidy` Plugin Integration:** When `SVX_BUILD_CLANG_TIDY_PLUGIN=ON` (host presets only, never ARM cross-compile), root `CMakeLists.txt` includes `add_subdirectory(tools/clang-tidy)` producing `build/<preset>/tools/clang-tidy/custom-style.so`.
   * Format all CMake files according to `.cmake-format.json` (4-space indent, 110-column limit, lowercase commands, uppercase keywords, `dangle_parens: true`).

#### Verification Command(s) / Done Criteria
```bash
cmake --list-presets=all
cmake-format --check CMakeLists.txt cmake/toolchains/arm-none-eabi-stm32g431.cmake cmake/SolvoxCompilerWarnings.cmake
```
* **Done Criteria:** `cmake --list-presets` lists all 13 §5 presets; every preset writes to `build/<presetName>` and emits `compile_commands.json` (for all §6 presets).

---

### Step 3: Minimal STM32G431 Bare-Metal Image & Linker Script (`firmware/stm32/`)

#### Objective & Rationale
Prove the `STM32G431CBT6`/`CBU6` cross-compilation pipeline, hardware memory map (**128 KiB Flash, 32 KiB SRAM**), link-time HAL seam (`SVX_STM32_PLATFORM=stm32`), zero-heap linker enforcement, and strict §3 Domain A compiler flags before FreeRTOS (`src/osal/`) and LL drivers (`src/hal_stm32/`) arrive in Milestone 4.

#### Files / Artifacts to Create or Update
* `firmware/stm32/CMakeLists.txt`
* `firmware/stm32/linker/STM32G431CBTx_FLASH.ld`
* `firmware/stm32/src/hal/hal_system.hpp` (platform-neutral HAL contract header: no vendor/RTOS/POSIX includes)
* `firmware/stm32/src/hal_stm32/startup_stm32g431cbtx.cpp` (or `.c` / `.s`: minimal Cortex-M4F vector table, `Reset_Handler`, `.data`/`.bss` init, CP10/CP11 FPU enable, `SystemInit`, default infinite-loop fault/IRQ handlers)
* `firmware/stm32/src/hal_stm32/hal_system_stm32.cpp` (minimal link-time `hal` implementation for `SVX_STM32_PLATFORM=stm32`)
* `firmware/stm32/src/hal_sim/hal_system_sim.cpp` (minimal link-time `hal` stub for `SVX_STM32_PLATFORM=sim` skeleton)
* `firmware/stm32/src/main.cpp` (entry point calling platform-neutral `app` + `hal` init)
* `firmware/stm32/src/app/version.hpp` & `firmware/stm32/src/app/version.cpp` (100% pure C++20, zero HAL/RTOS/POSIX/`sim_api` includes)
* `firmware/stm32/tests/CMakeLists.txt` & `firmware/stm32/tests/test_app_smoke.cpp` (GoogleTest host test for `stm32-host-test`)

#### Key Technical Details & Constraints
1. **Linker Script (`STM32G431CBTx_FLASH.ld`) & Memory Budget:**
   * Declare exact `STM32G431CBT6`/`CBU6` regions:
     * `FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 128K` (`131072` bytes)
     * `RAM (rwx)  : ORIGIN = 0x20000000, LENGTH = 32K` (`32768` bytes; linear contiguous mapping of 16 KiB SRAM1 at `0x20000000` + 6 KiB SRAM2 at `0x20004000` + 10 KiB CCM SRAM at `0x20005800`—document in linker comments that DMA buffers in M4 must stay in SRAM1/SRAM2 if peripheral DMA cannot access CCM, or split `RAM`/`CCMRAM` in M4 as needed while keeping total SRAM strictly ≤ 32 KiB).
   * Place `.isr_vector` first at `0x08000000`, followed by `.text`, `.rodata`, `.ARM.extab`/`.ARM.exidx`, `.preinit_array`/`.init_array` (required for `constexpr`/static C++ constructors), `.data` (`AT > FLASH`), `.bss`, and top-of-SRAM initial MSP (`_estack = ORIGIN(RAM) + LENGTH(RAM)`).
   * **Zero-Heap Enforcement:** Do **not** define `_end`/`end` heap symbols or link `_sbrk`; optionally add `--Wl,--undefined=...` / post-link `arm-none-eabi-nm` check rejecting `malloc`, `free`, `_sbrk`, `_malloc_r`, `operator new`.
   * Expected M1 static footprint: **< 4 KiB Flash (< 3.5%)**, **< 1 KiB static SRAM (< 3.5%)**, **0 B heap**.
2. **Exact Compiler & Linker Flags (`docs/PROJECT_SPEC.md` §3 Domain A):**
   * Compile flags on `stm32-debug` / `stm32-release`:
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
   * `startup_stm32g431cbtx.cpp` handler names (`Reset_Handler`, `NMI_Handler`, `HardFault_Handler`, `SystemInit`) match `firmware/stm32/.clang-tidy`'s `FunctionIgnoredRegexp` (`^([A-Za-z0-9_]+_IRQHandler|[A-Za-z]+_Handler|SystemInit|__retarget_lock_[a-z_]+)$`).
   * All variable/member initializations across C++ files MUST use direct brace initialization (`int value{ 0 };`) to satisfy `custom-brace-initialization` in `.clang-tidy`.

#### Verification Command(s) / Done Criteria
```bash
cmake --preset stm32-debug
cmake --build --preset stm32-debug
arm-none-eabi-size build/stm32-debug/firmware/stm32/solvox_stm32.elf
! arm-none-eabi-nm build/stm32-debug/firmware/stm32/solvox_stm32.elf | grep -E ' (malloc|free|_sbrk|_Znwj|_Znaj)$'

cmake --preset stm32-host-test
cmake --build --preset stm32-host-test
ctest --preset stm32-host-test --output-on-failure
```
* **Done Criteria:** `solvox_stm32.elf` links with zero warnings under `-Werror`, fits well inside 128 KiB Flash / 32 KiB SRAM with zero heap symbols, `build/stm32-debug/compile_commands.json` contains zero `hal_sim` or `sim_api` entries, and `stm32-host-test` passes `ctest`.

---

### Step 4: Multi-Domain Skeleton Targets & Headless Host Smoke Tests (`protocol`, `jetson`, `desktop`, `sim`)

#### Objective & Rationale
Populate clean, minimal skeleton targets for the remaining domains so every §5 preset configures (and all M1 CI presets build and pass `ctest` + `clang-tidy`) while establishing compile-time boundary enforcement from day one—specifically proving `cuda_core` C++14 isolation in `jetson-host-test` and Qt-free headless execution in `desktop-host-test`.

#### Files / Artifacts to Create or Update
* **SPI Protocol Contract Skeleton (full in M2):**
  * `firmware/shared/protocol/CMakeLists.txt` (`svx_protocol` header-only `INTERFACE` target)
  * `firmware/shared/protocol/include/svx/protocol/protocol_placeholder.hpp` (or `firmware/shared/protocol/messages.hpp` minimal namespace/version stub)
* **Jetson `cuda_core` & `scanner_app` Skeletons (full in M5–M7):**
  * `firmware/jetson/CMakeLists.txt`
  * `firmware/jetson/cuda_core/CMakeLists.txt` (`svx_cuda_core_cpuref` static library built strictly with `CXX_STANDARD 14`, `CXX_STANDARD_REQUIRED ON`, `CXX_EXTENSIONS OFF`)
  * `firmware/jetson/cuda_core/include/cuda_core_api.h` (`extern "C"` minimal stub valid in C11/C++14/C++20; full session ABI in M5)
  * `firmware/jetson/cuda_core/src/cuda_core_cpuref_stub.cpp` (C++14 compliant, respecting `firmware/jetson/cuda_core/.clang-tidy`)
  * `firmware/jetson/scanner_app/CMakeLists.txt` (C++20 library/executable wiring `src/platform/jetson/` vs `src/platform/sim/` via `SVX_SCANNER_PLATFORM`, linking `cuda_core/include` as `SYSTEM` per §6.6)
  * `firmware/jetson/scanner_app/src/scanner_smoke.hpp` & `scanner_smoke.cpp`
  * `firmware/jetson/scanner_app/src/platform/jetson/platform_jetson_stub.cpp`
  * `firmware/jetson/scanner_app/src/platform/sim/platform_sim_stub.cpp`
  * `firmware/jetson/tests/CMakeLists.txt` & `firmware/jetson/tests/test_jetson_smoke.cpp` (GoogleTest for `jetson-host-test`)
* **Desktop API & Qt-Free Desktop Core Skeletons (full in M3 & M8):**
  * `shared/desktop_api/CMakeLists.txt` (`svx_desktop_api` header-only `INTERFACE` target, C++20, OS-free, Qt-free)
  * `shared/desktop_api/include/svx/desktop_api/desktop_api_placeholder.hpp`
  * `shared/desktop_api/tests/CMakeLists.txt` & `shared/desktop_api/tests/test_desktop_api_smoke.cpp` (registered in **both** `desktop-host-test` and `jetson-host-test` per §6.5 / `.github/copilot-instructions.md` §5)
  * `apps/desktop_client/CMakeLists.txt` (unconditionally builds `src/core/` as `svx_desktop_core`; conditionally enters `src/qt/` and calls `find_package(Qt6 6.5 REQUIRED COMPONENTS Quick Quick3D QuickControls2 Network)` **only** when `SVX_BUILD_DESKTOP_QT=ON`)
  * `apps/desktop_client/src/core/client_core_smoke.hpp` & `client_core_smoke.cpp`
  * `apps/desktop_client/tests/CMakeLists.txt` & `apps/desktop_client/tests/test_client_core_smoke.cpp` (GoogleTest for `desktop-host-test`, zero Qt headers)
* **SIL Skeletons (full in M4 & M7):**
  * `shared/sim_api/CMakeLists.txt` & `shared/sim_api/include/svx/sim_api/sim_api_placeholder.hpp` (`svx_sim_api` header-only `INTERFACE` target)
  * `sim/CMakeLists.txt` & `sim/core/sim_core_stub.cpp` + minimal GTest smoke target for `sim-host-test` / `sil` configuration validity.

#### Key Technical Details & Constraints
1. **Header Path Alignment with `.clang-tidy`:**
   * Root `.clang-tidy` defines:
     `HeaderFilterRegex: '^(.*/)?(firmware/(shared/protocol|stm32/src|jetson/(scanner_app|cuda_core))|shared/(desktop_api|sim_api)|apps/desktop_client/src|sim/(core|world|d415|apps|gui))/.*'`
   * Place all skeleton headers under these exact directory prefixes so `clang-tidy` actively analyzes headers as well as `.cpp` translation units from Milestone 1 onward.
2. **`cuda_core` C++14 / `SYSTEM` Include Rule (`docs/PROJECT_SPEC.md` §6.6):**
   * `svx_cuda_core_cpuref` compiles with `CXX_STANDARD 14` so `clang-tidy` applies `firmware/jetson/cuda_core/.clang-tidy` (C++14 check set) to `cuda_core` sources and `cuda_core_api.h`.
   * C++20 consumers (`scanner_app`, `firmware/jetson/tests`) MUST consume `cuda_core/include` via `target_include_directories(... SYSTEM ...)` so `clang-tidy` does not flag C++14/C-ABI constructs in `cuda_core_api.h` under C++20 modernize rules.
3. **Strict Decoupling Invariants:**
   * `apps/desktop_client/` and `shared/desktop_api/` never `#include` anything from `firmware/` or `sim/`.
   * `firmware/` never `#include`s `<Q...>`.
   * `sim/` and `shared/sim_api/` never `#include` anything from `firmware/` or `apps/`.

#### Verification Command(s) / Done Criteria
```bash
# Jetson Tier 1 host build & test
cmake --preset jetson-host-test
cmake --build --preset jetson-host-test
ctest --preset jetson-host-test --output-on-failure

# Headless Qt-free Desktop host build & test
cmake --preset desktop-host-test
cmake --build --preset desktop-host-test
ctest --preset desktop-host-test --output-on-failure

# Skeleton preset configuration & build checks
for preset in stm32-release stm32-sim sim-host-test sil; do
  cmake --preset "${preset}"
  cmake --build --preset "${preset}"
done
```
* **Done Criteria:** `jetson-host-test` and `desktop-host-test` build cleanly (`-Werror`) and pass `ctest` on a container with no Qt SDK; `stm32-release`, `stm32-sim`, `sim-host-test`, and `sil` configure and build skeleton targets without errors.

---

### Step 5: Custom `clang-tidy` Plugin Verification & Repo-Wide Lint/Format Sweep

#### Objective & Rationale
Validate that `tools/clang-tidy/CMakeLists.txt` builds `custom-style.so` cleanly inside the DevContainer and that every C/C++ translation unit and header across all Milestone 1 presets passes `clang-format`, `cmake-format`, and `clang-tidy` (`WarningsAsErrors: "*"`, including `custom-brace-initialization`).

#### Files / Artifacts to Create or Update
* Any adjustments needed in Step 2–4 CMake/C++ files to achieve 0 warnings (or `cmake/run_clang_tidy.sh` helper script if desired for clean CI/developer invocation).

#### Key Technical Details & Constraints
1. **Plugin Loading (`custom-style.so`):**
   * Root `.clang-tidy` enables `custom-brace-initialization` in `Checks`. Running `clang-tidy` **without** `--load=build/<preset>/tools/clang-tidy/custom-style.so` fails or skips the custom check; therefore all `clang-tidy` invocations on C++ targets MUST pass `--load=build/<preset>/tools/clang-tidy/custom-style.so` (note: for `build/stm32-debug`, load `custom-style.so` built in `build/stm32-host-test`, since `stm32-debug` cross-compiles for ARM and cannot build a host `dlopen` shared module).
2. **ARM Cross-Target `clang-tidy` Flags:**
   * When linting `firmware/stm32/src/hal_stm32/*` against `-p build/stm32-debug`, pass `--extra-arg=--sysroot=$(arm-none-eabi-gcc -print-sysroot)` (and, if needed by `clang-tidy` to locate `arm-none-eabi` C++ standard library headers on Debian/Ubuntu where Newlib C++ headers live under `/usr/include/newlib/c++/<ver>`, pass the corresponding `-isystem` flags in the toolchain file or `--extra-arg` so `<cstdint>` resolves cleanly).
3. **Suppression Policy:**
   * Zero `// NOLINT` suppressions unless naming the exact check with a brief technical justification (as exemplified in `tools/clang-tidy/BraceInitializationCheck.cpp:91`).

#### Verification Command(s) / Done Criteria
```bash
# Formatting check
find firmware shared apps sim tools -type f \( -name '*.c' -o -name '*.cpp' -o -name '*.h' -o -name '*.hpp' -o -name '*.cu' -o -name '*.cuh' \) \
  -exec clang-format --dry-run --Werror {} +

# CMake formatting check
find . -path ./build -prune -o \( -name 'CMakeLists.txt' -o -name '*.cmake' \) -print \
  | xargs cmake-format --check

# clang-tidy across all M1 presets with custom-style.so loaded
PLUGIN="build/stm32-host-test/tools/clang-tidy/custom-style.so"
ARM_SYSROOT="$(arm-none-eabi-gcc -print-sysroot)"

clang-tidy --load="${PLUGIN}" -p build/stm32-host-test \
  firmware/stm32/src/app/*.cpp firmware/stm32/tests/*.cpp

clang-tidy --load="${PLUGIN}" -p build/stm32-debug --extra-arg="--sysroot=${ARM_SYSROOT}" \
  firmware/stm32/src/main.cpp firmware/stm32/src/hal_stm32/*.cpp

clang-tidy --load="build/jetson-host-test/tools/clang-tidy/custom-style.so" -p build/jetson-host-test \
  firmware/jetson/cuda_core/src/*.cpp firmware/jetson/scanner_app/src/*.cpp \
  firmware/jetson/scanner_app/src/platform/jetson/*.cpp firmware/jetson/tests/*.cpp

clang-tidy --load="build/desktop-host-test/tools/clang-tidy/custom-style.so" -p build/desktop-host-test \
  apps/desktop_client/src/core/*.cpp apps/desktop_client/tests/*.cpp shared/desktop_api/tests/*.cpp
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
     4. **Decoupling & SIL Grep Gates (`docs/PROJECT_SPEC.md` §6.5 & §7):** Fail immediately if any of the 4 forbidden dependency patterns match:
        ```bash
        ! grep -rEn '#include .*(cuda_core|librealsense2|spidev|gpiod|firmware/)' apps/ shared/desktop_api/
        ! grep -rEn '#include <Q' firmware/
        # Create empty/gitkeep or skeleton dirs if needed, or pass existing paths:
        ! grep -rEn 'sim_api|hal_sim' \
            firmware/stm32/src/app \
            firmware/stm32/src/hal \
            firmware/stm32/src/hal_stm32 \
            firmware/jetson/scanner_app/src/platform/jetson \
            apps/
        ! grep -rEn '#include .*(firmware/|apps/)' sim/ shared/sim_api/
        ```
        *(Include `firmware/stm32/src/osal` in the third grep gate as well—either with a `.gitkeep` directory in M1 or `2>/dev/null` only if absent—prefer creating `firmware/stm32/src/osal/.gitkeep` so the exact verbatim §6.5 grep command runs cleanly with zero flags suppressed!)*
   * **`stm32` (`stm32-host-test` + `stm32-debug` + `stm32-release` + `stm32-sim` configure):**
     * Build & run `ctest --preset stm32-host-test --output-on-failure`.
     * Build `stm32-debug` (`-Werror`), print `arm-none-eabi-size build/stm32-debug/firmware/stm32/solvox_stm32.elf` in the CI log + `$GITHUB_STEP_SUMMARY` (Exit Criterion 3), assert Flash ≤ 131072 B and SRAM ≤ 32768 B, and assert zero heap symbols via `arm-none-eabi-nm`.
     * Build `stm32-release` and `stm32-sim` skeleton targets.
     * Run `clang-tidy` (`custom-style.so`) on `stm32-host-test` and `stm32-debug` sources.
   * **`jetson-host` (`jetson-host-test`):**
     * Build & run `ctest --preset jetson-host-test --output-on-failure`.
     * Run `clang-tidy` (`custom-style.so`) on `jetson-host-test` sources.
   * **`desktop-host` (`desktop-host-test` — Qt-Free Proof, Exit Criterion 4):**
     * Explicitly verify `! command -v qmake && ! command -v qmake6` (proving no Qt SDK on runner).
     * Configure, build, and run `ctest --preset desktop-host-test --output-on-failure`.
     * Run `clang-tidy` (`custom-style.so`) on `desktop-host-test` sources.
   * **`sim-skeletons` (`sim-host-test` + `sil`):**
     * Configure and build skeleton targets so every non-Qt / non-CUDA preset in `CMakePresets.json` is verified in CI (Exit Criterion 1).
3. **Mandatory One-Time Negative CI Verification Procedure (Exit Criterion 2):**
   * Following `.github/skills/solvox-gitflow/SKILL.md` on the PR into `develop`:
     1. **Negative Test A (Formatting):** Commit a deliberate formatting violation (e.g., wrong brace placement / indentation in `firmware/stm32/src/app/version.cpp`), push to the feature branch, wait for `ci.yml` to fail on the `clang-format --dry-run --Werror` step, and record the failed GitHub Actions run URL & commit SHA.
     2. **Negative Test B (`-Werror` Compiler Warning):** Fix formatting, introduce a deliberate unused parameter or `-Wconversion` narrowing warning in `firmware/stm32/src/app/version.cpp` (or `solvox_stm32`), push, wait for `ci.yml` to fail on the `-Werror` compile step, and record the failed GitHub Actions run URL & commit SHA.
     3. **Clean Revert:** Revert the deliberate warning commit, push, verify all `ci.yml` jobs pass green on the PR targeting `develop`, and document both negative-test run links in the PR body.

#### Verification Command(s) / Done Criteria
```bash
gh pr checks <PR_NUMBER>
```
* **Done Criteria:** `ci.yml` passes green on a PR targeting `develop` alongside `branch-policy.yml` in `.github/workflows/`; CI logs display matching DevContainer tool versions, `stm32-debug` `arm-none-eabi-size` output, and Qt-free `desktop-host-test` execution; both negative CI failure runs (`clang-format` and `-Werror`) are linked in the PR description.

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
2. List the configure, build, and `ctest` commands for the applicable M1 presets, using the root `CMakePresets.json` workflows rather than ad-hoc CMake cache flags.
3. Include the ARM `arm-none-eabi-size` command and the zero-heap `arm-none-eabi-nm` symbol check for the `stm32-debug` image.
4. Include the exact `clang-format`, `cmake-format`, and `clang-tidy --load=.../custom-style.so` commands, including ARM cross-target `--sysroot` and `-isystem` arguments required for the `stm32-debug` compilation database.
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
  [Step 2: Root CMake + ARM Toolchain + All 13 CMakePresets.json Presets]
                /                                    \
               v                                      v
  [Step 3: STM32G431 Bare-Metal          [Step 4: Protocol, Jetson, Desktop
   Skeleton, 128K/32K Linker              (Qt-Free Core) & SIL Skeletons +
   Script & stm32-host-test]              jetson-host-test / desktop-host-test]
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
| **Step 3** (`firmware/stm32/` bare-metal & host test) | Step 2 | **Step 4** (other domain skeletons) & **Step 7** (Hardware) | Disjoint directories (`firmware/stm32/` vs `firmware/shared/`, `firmware/jetson/`, `shared/`, `apps/`, `sim/`); two implementers can build Step 3 and Step 4 concurrently |
| **Step 4** (`protocol`, `jetson`, `desktop`, `sim` skeletons) | Step 2 | **Step 3** (`firmware/stm32/`) & **Step 7** (Hardware) | Concurrent with Step 3 |
| **Step 5** (`custom-style.so` `clang-tidy` & format sweep) | Steps 1, 3, 4 | **Step 7** (Hardware) | Runs across combined Step 3 + Step 4 tree |
| **Step 6** (`ci.yml` + negative tests) | Steps 1–5 | **Step 7** (Hardware) | Executes on the PR into `develop` alongside `branch-policy.yml` |
| **Step 7** (P3449 DevKit QSPI → NVMe ≥ 10 cold boots) | Stock L4T R32.7.6 host + P3449 DevKit (**no software dependency on Steps 1–6**) | **Steps 1–6** (100% independent from Day 1) | Dedicated PR (`docs(jetson): record M1 P3449 QSPI flash and 10x NVMe cold-boot verification`) or included in the closing M1 PR |
| **Step 8** (`solvox-devcontainer` skill) | Steps 1–6 | **Step 7** (Hardware) | Final Step; codify only commands already verified inside `solvox-devcontainer:m1` |

---

## 4. Exit Criteria Traceability Matrix

A milestone closes only when **every** exit criterion from `docs/PROJECT_SPEC.md` §7 is proven by a named CI job, `ctest` run, or recorded hardware measurement in the closing PR(s).

| # | Milestone 1 Exit Criterion (`docs/PROJECT_SPEC.md` §7) | Implementing Step(s) | Automated Check / Measurement | Required Evidence in Closing PR(s) |
| :-: | :--- | :--- | :--- | :--- |
| **1** | Every CI preset configures and builds inside the DevContainer and in CI, and the `clang-format`/`clang-tidy` versions printed by CI match the DevContainer. | **Step 1, Step 2, Step 3, Step 4, Step 5, Step 6** | Container build + CI `toolchain-and-gates`, `stm32`, `jetson-host`, `desktop-host`, `sim-skeletons` jobs running inside `.devcontainer/Dockerfile`. | Local DevContainer version output vs. CI job log output showing identical `clang-format` & `clang-tidy` `X.Y.Z` versions and all CI presets configuring/building green. |
| **2** | `ci.yml` is green on a PR into `develop` next to `branch-policy.yml`. A deliberately misformatted file and a deliberate `-Werror` warning each fail CI (checked once, noted in the PR). | **Step 5, Step 6** | `.github/workflows/ci.yml` status checks on PR → `develop`; 2 temporary negative-test commits pushed and reverted prior to merge. | Green `ci.yml` PR checks + explicit links/run IDs in the PR description to (a) the failed `clang-format --dry-run --Werror` CI run and (b) the failed `-Werror` compile CI run. |
| **3** | `stm32-debug` links a minimal Cortex-M4F image with the G431 linker script (128 KiB Flash / 32 KiB SRAM regions), and CI prints the size report. | **Step 2, Step 3, Step 6** | `cmake --build --preset stm32-debug` (`-mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard -Werror` + `STM32G431CBTx_FLASH.ld`) + `arm-none-eabi-size` + `arm-none-eabi-nm` zero-heap check. | CI log & step summary showing `arm-none-eabi-size` `.text`/`.data`/`.bss` breakdown within 128 KiB Flash / 32 KiB SRAM and 0 heap symbols (`malloc`/`_sbrk`/`new`). |
| **4** | `desktop-host-test` configures and passes on a runner with no Qt SDK. | **Step 1, Step 2, Step 4, Step 6** | `cmake --preset desktop-host-test && cmake --build --preset desktop-host-test && ctest --preset desktop-host-test --output-on-failure` inside the Qt-free DevContainer CI image (`SVX_BUILD_DESKTOP_QT=OFF`). | Green `desktop-host` CI job log confirming absence of `qmake`/`qmake6`/Qt6 dev packages and 100% passing `ctest --preset desktop-host-test`. |
| **5** | P3449 DevKit: clean QSPI NOR flash of stock L4T R32.7.6 via `USB0` Force Recovery, then U-Boot distro-boot from NVMe (`Scanning nvme 0:1`) for ≥ 10 consecutive cold boots, with full `ttyS0` logs captured and open items ticked off in `docs/jetson_bringup.md` §4 (0 uncorrected AER errors on DevKit riser; Turing Pi 2 Gen2 x4 not repeated). | **Step 7** | `sudo ./flash.sh jetson-nano-qspi internal` over `USB0` RCM + ≥ 10 power-cut cold boots logged on `ttyS0` (`115200 8N1`) + `dmesg` AER check (`0` uncorrected errors). | Updated `docs/jetson_bringup.md` (§4 M1 checkboxes marked `[x]` + summary table) and captured `ttyS0` cold-boot log artifact / transcript attached or linked in the PR. |

---

## 5. Risks, Assumptions & Mitigations

1. **LLVM/Clang Package Skew Breaking `tools/clang-tidy/CMakeLists.txt`:**
   * *Risk:* Ubuntu default `clang-tidy` meta-packages sometimes point `/usr/bin/clang-tidy` to one LLVM major version while `llvm-dev` points `/usr/bin/llvm-config` to another, causing `tools/clang-tidy/CMakeLists.txt` to abort with `"No matching LLVM/Clang development toolchain found"`.
   * *Mitigation:* Install a single explicit versioned LLVM suite (`clang-19`, `clang-format-19`, `clang-tidy-19`, `llvm-19-dev`, `libclang-19-dev`, `libclang-cpp19-dev`) and set `ENV CLANG_TOOLCHAIN_BIN_DIR=/usr/lib/llvm-19/bin` plus matching `/usr/bin` alternatives in `.devcontainer/Dockerfile`.
2. **ARM Cross-Target `clang-tidy` Header Lookup (`<cstdint>` / `<type_traits>`):**
   * *Risk:* Host `clang-tidy` analyzing `build/stm32-debug/compile_commands.json` uses Clang's frontend rather than `arm-none-eabi-g++`'s built-in include search list, which can fail to find `<cstdint>` if only `--sysroot` is passed on Ubuntu (`libstdc++-arm-none-eabi-newlib` places C++ headers under `/usr/include/newlib/c++/<gcc-ver>` and `/usr/include/newlib`).
   * *Mitigation:* Query `arm-none-eabi-g++ -E -x c++ - -v < /dev/null` during Step 5 and pass the exact `-isystem` / `--sysroot` flags to the `stm32-debug` `clang-tidy` invocation (or helper script) so bare-metal C++20 files lint cleanly with zero false header errors.
3. **GitHub Actions Build Time for `.devcontainer/Dockerfile`:**
   * *Risk:* Rebuilding the DevContainer from scratch on every PR adds 2–4 minutes of `apt-get` overhead.
   * *Mitigation:* Use `docker/build-push-action` with GitHub Actions layer caching (`cache-from: type=gha`, `cache-to: type=gha,mode=max`) keyed on `hashFiles('.devcontainer/Dockerfile')`, keeping warm PR runs under ~60–90 seconds.
4. **P3449 DevKit 5 V Barrel Supply Brownout During NVMe Spin-Up:**
   * *Risk:* Powering the P3449 DevKit via `USB0` Micro-USB instead of the J25 5 V DC barrel jack can brown out during NVMe PCIe initialization and cause spurious cold-boot resets.
   * *Mitigation:* Power the P3449 DevKit exclusively via a regulated 5 V / ≥ 4 A barrel supply (J48 jumper installed); disconnect or isolate `USB0` host power after the Force Recovery QSPI flash completes before starting the 10× cold-boot sequence.