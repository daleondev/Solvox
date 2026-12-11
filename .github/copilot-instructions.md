# Solvox – Global Copilot & Project Rules

This repository contains the **Solvox** project (autonomous 3D scanning & CAD inspection station). Always read `docs/PROJECT_SPEC.md` first for architectural or interface questions (roadmap: §7, 12 milestones with exit criteria; living-architecture policy: §8).

## 1. Domains & Strict Architectural Boundaries
The monorepo uses a unified **`src/` tree** plus top-level **`yocto/`**, **`hardware/`**, and **`mechanical/`**. Cross-domain access is allowed only through named contracts:
- **`src/firmware/shared/protocol/` (`svx::firmware::protocol`) + `tests/`:** Header-only C++20 CS-framed fixed-size SPI DMA frames with CRC-16-CCITT, explicit little-endian serialization, no COBS, no heap, and next-transfer slave replies. Preserve `PROTOCOL_VERSION`, heartbeat, UI/status, and clean-shutdown semantics.
- **`src/firmware/motion/`:** `app/`, `hal/{concepts.hpp,stm32/,desktop/}`, `osal/{concepts.hpp,stm32/,desktop/}`, `linker/`, `tests/`. `app/` is platform/RTOS-independent; exactly one HAL and OSAL implementation is linked via concepts/link-time seams, never virtual dispatch or shared-code `#ifdef`. `stm32` remains static-allocation FreeRTOS; `desktop` is independently runnable for SIL. Encoder/tilt tracking, power-button/shutdown, ROM update, timer PWM/DMA, and E-stop invariants are unchanged.
- **`src/firmware/scanner/`:** `cuda_core/`, `platform/{jetson,desktop}/`, `link/`, `tests/`. `scanner-jetson` is GCC 11+ C++20 consuming prebuilt `cuda_core`; `scanner-desktop` uses `svx_cuda_core_cpuref`. Jetson hardware uses RealSense RSUSB, `/dev/spidev0.0`, and **libgpiod v1** on L4T Kernel 4.9. It owns extrinsic calibration, initial `SE(3)`, and pre-`MOTION_READY` frame rejection. `link/` is the sole non-blocking PC-link boundary and consumes `svx::api::client`.
- **`src/firmware/scanner/cuda_core/`:** CUDA 10.2/GCC 8/C++14/`sm_53`, prebuilt for Jetson. It exposes only the session-level `extern "C"` POD C-ABI (`create` → `integrate` → `extract_mesh` → `align_and_compare` → `destroy`) with explicit destroy/free functions and keeps cropping, ICP/refinement, base closure, alignment, and tracked TSDF pooling internal. No STL crosses the ABI. `svx_cuda_core_cpuref` implements the same ABI.
- **`src/apps/client/` (`svx_client`):** `core/`, `qt/`, `qml/`, `shaders/`, `tests/`. `core/` is Qt-free; Qt ≥ 6.5 Quick/Quick 3D stays in `qt/`/QML. It links only `svx::api::client` plus Qt and remains non-safety-critical/device-authoritative.
- **`src/apps/simulation/` (`svx_simulation`):** Native desktop simulation plus headless world and `tests/`; launches independently built `motion-desktop` and `scanner-desktop`, connects both through `svx::api::simulation`, and optionally connects `svx_client`. It contains no firmware/client source and depends only on the two shared API contracts.
- **`src/shared/api/client/` (`svx::api::client`) + `tests/`:** Header-only C++20, Qt/OS/allocation-free PC ↔ scanner framing (24-byte LE header, CRC-32C, versioning, lease, bounded bulk/mesh); lengths are checked before allocation.
- **`src/shared/api/simulation/` (`svx::api::simulation`) + `tests/`:** Header-only, OS/allocation/exception-free SIL codec over `AF_UNIX SOCK_SEQPACKET`, preserving the 16-byte `"SVXS"` header and per-datagram CS-frame reply semantics.
- **`yocto/meta-solvox/`:** All custom Yocto machine/pinmux, DTS, recipes, USB gadget, networkd, avahi, and kernel fragments. Never modify upstream layers; preserve device-only USB0/`FORCE_RECOVERY*`, `SXBR0` networking, and enabled PCIe root port 1.
- **`hardware/`:** The Hardware Pillar owns the KiCad 4-layer carrier project and its machine-readable reports. `hardware/contracts/pinout_contract.md` is the versioned STM32/Jetson/pinout boundary consumed by motion firmware and `yocto/meta-solvox/`; `hardware/exports/carrier_pcb.step` and `carrier_pcb_outline.dxf` are the versioned board envelope boundary consumed by `mechanical/`. Never regenerate or edit them from software consumers.
- **`mechanical/`:** The Construction Pillar owns Fusion 360/FDM source, reports, and exports. `mechanical/contracts/kinematics_contract.json` plus `mechanical/exports/*.stl`/`solvox_rig.step` are versioned SE(3), crop, inertia, and visualization contracts consumed by `src/apps/simulation/` and `src/firmware/scanner/`. Software CMake must have no Fusion 360 dependency.

## 2. Hard Embedded Rules (`src/firmware/motion/` & `src/firmware/shared/protocol/`)
- **Hardware Limits:** `STM32G431CBT6`/`CBU6` — **128 KB Flash, 32 KB SRAM** (including per-task static FreeRTOS stacks).
- **Compiler Flags:** `-std=c++20 -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -fno-exceptions -fno-rtti -Wall -Wextra -Wconversion -Wdouble-promotion -Werror`.
- **Memory (Unconditional):** No dynamic heap allocation anywhere (`new`, `malloc`, `pvPortMalloc`, `std::vector`, `std::string`, `std::function`, etc.—not even during initialization). Use static FreeRTOS primitives (`xTaskCreateStatic`, `xQueueCreateStatic`) in `src/firmware/motion/osal/stm32/`, `etl::` (Embedded Template Library), or fixed-size static arrays.
- **Real-Time, FreeRTOS & ISRs:** Generate `STEP` pulses via STM32 hardware timers (PWM/DMA bursts, not one CPU interrupt per step). No blocking delays, no I/O, and no non-`FromISR` FreeRTOS calls in ISRs. Respect `configMAX_SYSCALL_INTERRUPT_PRIORITY` when calling `*FromISR()` APIs; use `std::atomic` / lock-free SPSC ring buffers or FreeRTOS task notifications/queues for ISR ↔ task synchronization; reserve `volatile` strictly for MMIO hardware registers.
- **Desktop Port (`hal/desktop/`, `osal/desktop/`):** Never call FreeRTOS APIs from non-FreeRTOS pthreads; I/O threads block signals and hand data over via SPSC/atomics + `VirtualNvic`, dispatched from the tick hook with `*FromISR()` only. Use the command-rate stepper model, static buffers, and keep interrupt configuration only in `osal/stm32/`.
- **Safety & Hardware Interfaces:** Physical E-stop cuts TMC2209 `EN` directly in hardware (`EMERGENCY_STOP` over SPI is software-only secondary protection). All motor movements must respect limit switches, hardware watchdog, periodic host heartbeat/keepalive timeout, and FreeRTOS stack overflow checks (`configCHECK_FOR_STACK_OVERFLOW`). `SPI0` + `DATA_READY` level shifting (3 Jetson→STM32 + 2 STM32→Jetson) uses `TXU0304` + a 1-channel unidirectional shifter (e.g., `SN74AXC1T45` / `TXU0101`), never auto-bidirectional `TXB0104`.

## 3. Hard CUDA Rules (`src/firmware/scanner/cuda_core/`)
- **Target Architecture & Compatibility:** Target Jetson Nano Maxwell **`sm_53`** (`-gencode arch=compute_53,code=sm_53`). No C++17/20 features or Volta+ warp primitives in `.cu` files or internal CUDA headers (limit: CUDA 10.2 / GCC 8 / C++14).
- **System-Wide 4 GB Shared RAM Budget:** The Jetson Nano has **4 GB unified RAM** shared across OS, `librealsense2` buffers, TSDF `cudaMalloc` pool, Marching Cubes output, CAD search structure, and the `desktop_link` server (≤ 32 MB bounded buffers; stream, never fully buffer, meshes/CAD/export files)—and `cudaMalloc` consumes **non-swappable physical RAM**. Never allocate the TSDF volume as a dense 3D array; **Voxel Hashing (Sparse TSDF)** with a configurable `cudaMalloc` pool cap (e.g., ≤ 1.2–1.5 GB) and explicit pool tracking is mandatory (avoid uncontrolled `cudaMallocManaged` thrashing).
- **Pipeline & ABI Ownership:** `cuda_core_api.h` exposes a session-level `extern "C"` API (`create` → `integrate` → `extract_mesh` → `align_and_compare` → `destroy`) that compiles cleanly as C11, C++14, and C++20. Pipeline must include background/turntable volume cropping before TSDF integration, watertight base closure, and CAD-to-scan alignment (coarse + ICP) before deviation heatmap calculation. Never `free()`/`delete` `cuda_core` allocations from the scanner executable; always provide and call `svx_*_destroy()` / `svx_*_free()`.
- **Desktop GPU SIL:** `.cu` code must not contain desktop-only `#ifdef` paths, CUDA runtime APIs newer than 10.2, or unified-memory aliasing assumptions; `cuda-core-desktop` uses `CMAKE_CUDA_ARCHITECTURES=53-virtual` and the identical pool cap.

## 4. Desktop Client & PC-Link Rules (`src/apps/client/`, `src/shared/api/client/`, `src/firmware/scanner/link/`)
- Never `find_package(Qt6)` outside the client CMake branch; protocol/headless tests must build without any Qt SDK.
- Keep protocol logic socket-/Qt-free (`LinkSession`, `ClientSession`) so it is host-testable; sockets/`QTcpSocket` are thin adapters.
- Reject oversized/invalid frames before allocation; validate mesh indices < vertexCount and transfer CRC before rendering.
- `desktop_link` never blocks SPI/heartbeat or orchestration threads (bounded queues, latest-value mailboxes); client loss only releases the control lease.
- LAN control requires a physical-presence pairing secret authenticated via per-connection HMAC-SHA256 challenge-response (trusted local LAN); USB (`sxbr0`) peers are implicitly trusted.
- Qt code: `QT_NO_KEYWORDS` (`Q_SIGNALS`/`Q_SLOTS`/`Q_EMIT`), AUTOMOC (never `#include "moc_*.cpp"`), parent-child ownership for QObjects, `std::memcpy` (not `reinterpret_cast`) when packing vertex buffers.
- Trust class is derived from the accepted socket's local address (`--trust-cidr`), never from sim-specific flags; the client's `--endpoint` override is generic.

## 5. Mandatory Verification After Code Changes
**C++ File Naming:** C++ files centered around a single class/struct use **PascalCase matching the class name** (e.g., `SlaveStaging.hpp`, `FirmwareRunner.hpp`); utility, collection, free-function, umbrella, entrypoint, and test files use **`snake_case`** (e.g., `crc16.hpp`, `codec.hpp`, `main.cpp`, `test_*.cpp`).

Run the appropriate checks from the repository root (`CMakePresets.json`) after every change before marking a task complete:
- **Orthogonal preset matrix:** configure orthogonally with `SVX_TARGET`, `SVX_MOTION_PLATFORM`, `SVX_SCANNER_PLATFORM`, and `SVX_BUILD_TESTS`. Supported named presets are:
  - `tools`;
  - `motion-stm32-debug`, `motion-stm32-release`;
  - `motion-desktop-debug`, `motion-desktop-release`;
  - `scanner-jetson-debug`, `scanner-jetson-release`;
  - `scanner-desktop-debug`, `scanner-desktop-release`;
  - `cuda-core-jetson`, `cuda-core-jetson-check`, `cuda-core-desktop`;
  - `client-debug`, `client-release`;
  - `simulation-debug`, `simulation-release`.
- Build the dedicated `tools` preset first when the checker plugin is needed; consume `build/tools/tools/clang-tidy/custom-style.so` (built once), never bake the plugin into another preset.
- **Motion / Protocol:**
  ```bash
  cmake --build --preset motion-desktop-debug && ctest --preset motion-desktop-debug --output-on-failure
  cmake --build --preset motion-desktop-release && ctest --preset motion-desktop-release --output-on-failure
  cmake --build --preset motion-stm32-debug
  cmake --build --preset motion-stm32-release
  ```
- **Scanner / CUDA (3-Tier Verification Strategy):**
  - **Tier 1 (host automated — CPU reference, mocks):**
    ```bash
    cmake --build --preset scanner-desktop-debug && ctest --preset scanner-desktop-debug --output-on-failure
    cmake --build --preset scanner-desktop-release && ctest --preset scanner-desktop-release --output-on-failure
    ```
  - **Tier 2 (compile-only automated):** Run `cuda-core-jetson-check` using the CUDA 10.2 container with GCC 8, C++14, and `sm_53` whenever `.cu`/CUDA headers change. `cuda-core-jetson` builds and installs the aarch64 production artifact; `scanner-jetson-debug`/`release` use GCC 11+ and consume that artifact.
  - **Tier 3 (On-device manual):** Manual on-Jetson integration, kernel execution, and system-wide 4 GB shared RAM verification.
- **Yocto (`yocto/meta-solvox/`):** Run recipe/DTS syntax checks and a `bitbake` parse check whenever modifying recipes, machine/pinmux configs, or `.dts` files.
- **Client / PC Link:**
  ```bash
  cmake --build --preset client-debug && ctest --preset client-debug --output-on-failure
  cmake --build --preset client-release && ctest --preset client-release --output-on-failure
  cmake --build --preset client-debug --target all_qmllint && qmlformat -i <modified_qml_files>
  ```
- **Simulation / SIL:**
  ```bash
  cmake --build --preset simulation-debug && ctest --preset simulation-debug --output-on-failure
  cmake --build --preset simulation-release && ctest --preset simulation-release --output-on-failure
  ```
  `cuda-core-desktop` is manual desktop GPU SIL (CUDA 11.8–12.x, `53-virtual`, C++14) and never replaces Tier 2/3.
- **Hardware / KiCad (`hardware/`):** Run `kicad-cli sch erc` and `kicad-cli pcb drc --schematic-parity` with `--severity-error --exit-code-violations`, persist the JSON reports, and regenerate `carrier_pcb.step` plus `carrier_pcb_outline.dxf` whenever board outline, mounting holes, connectors, or tall components change. Keep `pinout_contract.md` synchronized.
- **Mechanical / CAD (`mechanical/`):** Persist Fusion 360 MCP swept-motion verification to `mechanical/reports/cad_verification.json`: zero interferences through the full turntable/tilt range and both D415 mount positions; every body ≤ 220 × 220 × 220 mm, structural overhangs ≤ 45°, and HDT ≥ 75 °C in thermal/load parts. Regenerate `*.stl` and `kinematics_contract.json`; run simulation and scanner-desktop contract tests for changed mesh/kinematic exports.
- **Decoupling and SIL grep gates (all must return nothing):**
  ```bash
  grep -rEn '#include .*(cuda_core|librealsense2|spidev|gpiod|firmware/)' src/apps/client/ src/shared/api/client/
  grep -rEn '#include <Q' src/firmware/
  grep -rEn 'api/simulation|hal/desktop|osal/desktop' src/firmware/motion/app src/firmware/motion/hal/concepts.hpp src/firmware/motion/hal/stm32 src/firmware/motion/osal/concepts.hpp src/firmware/motion/osal/stm32 src/firmware/scanner/platform/jetson src/apps/client/
  grep -rEn '#include .*(firmware/|apps/client/)' src/apps/simulation/ src/shared/api/simulation/
  ```
- **Formatting & Static Analysis (All Modified C/C++ Files):**
  - Format all modified C/C++/CUDA files (including `.cu`/`.cuh`):
    ```bash
    clang-format -i <modified_files>
    ```
  - Run `clang-tidy` against the matching compile database, passing `--load=build/tools/tools/clang-tidy/custom-style.so` when the custom plugin is used:
    - Motion/protocol: `-p build/motion-desktop-debug`; target `stm32` files use `-p build/motion-stm32-debug --extra-arg=--sysroot=<arm-none-eabi-sysroot>`.
    - Scanner/client/simulation: use `-p build/scanner-desktop-debug`, `-p build/scanner-jetson-debug`, `-p build/client-debug`, or `-p build/simulation-debug` as applicable; build Qt-generated headers first.
    - `.cu`/`.cuh` use `clang-format` plus Tier 2 `nvcc` only, never `clang-tidy`.
  - Zero `clang-tidy` warnings are required (`WarningsAsErrors: "*"`). `// NOLINT` (as well as `NOLINTNEXTLINE` / `NOLINTBEGIN`) is forbidden unless it names the specific check(s) and includes a brief technical justification.
  - Every preset requiring analysis must set `CMAKE_EXPORT_COMPILE_COMMANDS=ON` and `"binaryDir": "${sourceDir}/build/${presetName}"`; the `tools` preset uses `build/tools`.

## 6. Git, Branching & Issue Tracking Workflow
- `develop` is the default integration branch; `main` holds tagged production releases only.
- **No direct commits** to `main` or `develop` (enforced by GitHub branch rules).
- Every new feature or fix must be developed on a dedicated branch (`feature/<name>` or `fix/<name>`) branched from `develop` and merged back into `develop` via a Pull Request (see `.github/skills/solvox-gitflow/SKILL.md`).
- **Execution tracking (`solvox-github-tracking`):** `docs/PROJECT_SPEC.md` is the sole source of truth for specifications and exit criteria; GitHub Milestones (`M1`–`M12`) and Issues track live execution state only. Create work-package issues just-in-time for the active milestone, link PRs with `Closes #<id>` / `Refs #<id>`, and track cross-discipline contract handoffs with `handoff:cross-pillar` + `contract` labels.
- Releases are cut on a `release/vX.Y.Z` branch created from `develop`, tagged (`vX.Y.Z`), and merged into `main` (and back-merged into `develop` if release fixes were added) via Pull Request. PRs into `main` are enforced by the `enforce-release-to-main` GitHub Actions required status check, which requires a `release/vX.Y.Z` head branch with a matching `vX.Y.Z` git tag pointing to the PR head commit.

## 7. Living Architecture & Iterative Refinement (`docs/PROJECT_SPEC.md` §7–§8)
- **Iterative, not frozen:** Architectural adjustments in any milestone are expected and encouraged whenever implementation, SIL testing, or hardware bring-up reveals a cleaner or more practical solution.
- **Freedom inside the active module:** Classes, threading models, state machines, data structures, internal helpers, and module-local interfaces of the module being implemented may change freely; `docs/PROJECT_SPEC.md` is not a blocker. The safety, real-time, memory-budget, toolchain, and boundary invariants in §1–§5 and PROJECT_SPEC §8.2 must hold, and all §5 verification gates must still pass. If a §3–§6 description becomes inaccurate, update it in the same PR (at the latest in the milestone-closing PR).
- **Controlled evolution of cross-module/cross-pillar contracts:** `src/firmware/shared/protocol/`, `src/shared/api/client/`, `src/shared/api/simulation/`, the `svx_*` C-ABI, PCB pinouts/geometry, mechanical kinematics/meshes, and system-level decisions may be revised in later milestones. Every such change updates `docs/PROJECT_SPEC.md` (plus `docs/protocol_spec.md` / `docs/desktop_api_spec.md` where applicable) **in the same PR**, bumps the matching version (`PROTOCOL_VERSION`, `API_VERSION_MAJOR.MINOR`, simulation API version, `svx` ABI version, `PCB_PINOUT_CONTRACT_VERSION`, `PCB_MECH_CONTRACT_VERSION`, or `CAD_KINEMATICS_CONTRACT_VERSION`), updates both sides + tests (or lands contract-first), and adds a PROJECT_SPEC §8.4 entry. Cross-pillar changes stop at the human PM for coordinated producer/consumer work.
- **Milestones:** Work maps to the 12-milestone roadmap (PROJECT_SPEC §7). A milestone closes only when every exit criterion is shown by a named CI job / `ctest` label or a recorded measurement.