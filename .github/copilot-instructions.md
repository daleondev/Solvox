# Solvox – Global Copilot & Project Rules

This repository contains the **Solvox** project (autonomous 3D scanning & CAD inspection station). Always read `docs/PROJECT_SPEC.md` first for architectural or interface questions.

## 1. Domains & Strict Architectural Boundaries
The monorepo contains **2 target firmware projects** (`firmware/stm32/` and `firmware/jetson/`, organized into 4 software domains) + 1 shared protocol contract. Code may only cross domain boundaries via defined contracts:
- **`firmware/shared/protocol/`:** Header-only C++20 fixed-size SPI DMA frames + CRC-16-CCITT + message structs (CS-framed, no COBS). Shared by Jetson (SPI Master) and STM32 (SPI Slave) with explicit **next-transfer SPI slave reply semantics**, `PROTOCOL_VERSION` handshake, periodic heartbeat/keepalive, UI button/status display updates, and clean-shutdown request/ack messages (`MOTION_READY` carries encoder/step angles without `timestamp_us`). No platform dependencies, no heap allocation, little-endian wire encoding, explicit byte serialization (no packed-struct pointer casts), and fixed static MTU.
- **`firmware/stm32/` (STM32G431 FreeRTOS C++20):** Static FreeRTOS allocation only (`configSUPPORT_STATIC_ALLOCATION = 1`, `configSUPPORT_DYNAMIC_ALLOCATION = 0`). Strict separation between `src/app/` (platform- and RTOS-independent, 100% host-testable), `src/osal/` (FreeRTOS tasks, queues, timers, synchronization), and `src/hal/` (STM32G4 LL drivers, SPI Slave DMA, timer PWM/DMA burst `STEP` generation, ISRs & startup). The optional Debug CLI UART uses static DMA ring buffers in `src/hal/` and a low-priority static FreeRTOS task in `src/osal/` (strictly non-blocking, zero heap). Always-on MCU handles physical power-button / clean-shutdown signaling to Jetson (carrier power sequencing is enforced by a dedicated hardware power sequencer) and supports in-system ROM bootloader updates via Jetson-driven `NRST`/`BOOT0`. Turntable position uses magnetic/quadrature encoder; tilt axis is tracked via homing + step counting unless a second encoder is fitted.
- **`firmware/jetson/cuda_core/` (CUDA 10.2 / C++14 / `sm_53`):** Must compile with `nvcc` + **GCC 8**. Exposes exclusively a **session-level `extern "C"` POD C-ABI** (`create` → `integrate` → `extract_mesh` → `align_and_compare` → `destroy` in `cuda_core_api.h`, valid in C11/C++14/C++20) with explicit `svx_*_destroy()` / `svx_*_free()` ownership functions; keeps filtering, background/turntable cropping, and ICP internal, and owns pose refinement, watertight base closure, and CAD-to-scan alignment. No STL types across the ABI boundary!
- **`firmware/jetson/scanner_app/` (Jetson C++20 / GCC 11+):** Links against `cuda_core` and `librealsense2` (`-DFORCE_RSUSB_BACKEND=ON`), drives STM32 over `/dev/spidev0.0` + **`libgpiod` v1 API** on `DATA_READY` IRQ (L4T Kernel 4.9 does not support `libgpiod` v2), owns camera-to-turntable extrinsic calibration and initial `SE(3)` pose conversion, and in stop-and-go mode discards frames arriving before `MOTION_READY` + 1 exposure interval (no D415 hardware sync).
- **`firmware/jetson/yocto/meta-solvox/`:** Yocto Kirkstone (4.0 LTS) + `meta-tegra` (`kirkstone-l4t-r32.7.x`), L4T Kernel 4.9, boot via QSPI -> M.2 NVMe (`PCIE0` x4). Running `P3448-0000` on a custom carrier requires a **custom Yocto machine definition + bootloader pinmux configuration** (`SPI0`, `DATA_READY` GPIO, `PCIE0`), not just a `.dts` edit. Never modify upstream layers (`poky`, `meta-tegra`); keep all customizations in `firmware/jetson/yocto/meta-solvox/` via `.bbappend` files and custom recipes.

## 2. Hard Embedded Rules (`firmware/stm32/` & `firmware/shared/protocol/`)
- **Hardware Limits:** `STM32G431CBT6`/`CBU6` — **128 KB Flash, 32 KB SRAM** (including per-task static FreeRTOS stacks).
- **Compiler Flags:** `-std=c++20 -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -fno-exceptions -fno-rtti -Wall -Wextra -Wconversion -Wdouble-promotion -Werror`.
- **Memory (Unconditional):** No dynamic heap allocation anywhere (`new`, `malloc`, `pvPortMalloc`, `std::vector`, `std::string`, `std::function`, etc.—not even during initialization). Use static FreeRTOS primitives (`xTaskCreateStatic`, `xQueueCreateStatic`) in `src/osal/`, `etl::` (Embedded Template Library), or fixed-size static arrays.
- **Real-Time, FreeRTOS & ISRs:** Generate `STEP` pulses via STM32 hardware timers (PWM/DMA bursts, not one CPU interrupt per step). No blocking delays, no I/O, and no non-`FromISR` FreeRTOS calls in ISRs. Respect `configMAX_SYSCALL_INTERRUPT_PRIORITY` when calling `*FromISR()` APIs; use `std::atomic` / lock-free SPSC ring buffers or FreeRTOS task notifications/queues for ISR ↔ task synchronization; reserve `volatile` strictly for MMIO hardware registers.
- **Safety & Hardware Interfaces:** Physical E-stop cuts TMC2209 `EN` directly in hardware (`EMERGENCY_STOP` over SPI is software-only secondary protection). All motor movements must respect limit switches, hardware watchdog, periodic host heartbeat/keepalive timeout, and FreeRTOS stack overflow checks (`configCHECK_FOR_STACK_OVERFLOW`). `SPI0` + `DATA_READY` level shifting (3 Jetson→STM32 + 2 STM32→Jetson) uses `TXU0304` + a 1-channel unidirectional shifter (e.g., `SN74AXC1T45` / `TXU0101`), never auto-bidirectional `TXB0104`.

## 3. Hard CUDA Rules (`firmware/jetson/cuda_core/`)
- **Target Architecture & Compatibility:** Target Jetson Nano Maxwell **`sm_53`** (`-gencode arch=compute_53,code=sm_53`). No C++17/20 features or Volta+ warp primitives in `.cu` files or internal CUDA headers (limit: CUDA 10.2 / GCC 8 / C++14).
- **System-Wide 4 GB Shared RAM Budget:** The Jetson Nano has **4 GB unified RAM** shared across OS, `librealsense2` buffers, TSDF `cudaMalloc` pool, Marching Cubes output, CAD search structure, and Web UI—and `cudaMalloc` consumes **non-swappable physical RAM**. Never allocate the TSDF volume as a dense 3D array; **Voxel Hashing (Sparse TSDF)** with a configurable `cudaMalloc` pool cap (e.g., ≤ 1.2–1.5 GB) and explicit pool tracking is mandatory (avoid uncontrolled `cudaMallocManaged` thrashing).
- **Pipeline & ABI Ownership:** `cuda_core_api.h` exposes a session-level `extern "C"` API (`create` → `integrate` → `extract_mesh` → `align_and_compare` → `destroy`) that compiles cleanly as C11, C++14, and C++20. Pipeline must include background/turntable volume cropping before TSDF integration, watertight base closure, and CAD-to-scan alignment (coarse + ICP) before deviation heatmap calculation. Never `free()`/`delete` `cuda_core` allocations from `scanner_app`; always provide and call `svx_*_destroy()` / `svx_*_free()`.

## 4. Mandatory Verification After Code Changes
Run the appropriate checks from the repository root (`CMakePresets.json`) after every change before marking a task complete:
- **STM32 / Protocol:**
  ```bash
  cmake --build --preset stm32-host-test && ctest --preset stm32-host-test --output-on-failure
  cmake --build --preset stm32-debug
  ```
- **Jetson / CUDA (3-Tier Verification Strategy):**
  - **Tier 1 (Host automated — CPU reference + mocks):**
    ```bash
    cmake --build --preset jetson-host-test && ctest --preset jetson-host-test --output-on-failure
    ```
  - **Tier 2 (Compile-only automated — CUDA 10.2 Docker container):** Run the `nvcc` + GCC 8 (`sm_53`, C++14) compile gate (e.g., `jetson-cuda-build` preset / Dockerized compile command) whenever `.cu` files or CUDA headers change.
  - **Tier 3 (On-device manual):** Manual on-Jetson integration, kernel execution, and system-wide 4 GB shared RAM verification.
- **Yocto (`firmware/jetson/yocto/`):** Run recipe/DTS syntax checks and a `bitbake` parse check whenever modifying recipes, machine/pinmux configs, or `.dts` files.
- **Formatting & Static Analysis (All Modified C/C++ Files):**
  - Format all modified C/C++/CUDA files (including `.cu`/`.cuh`):
    ```bash
    clang-format -i <modified_files>
    ```
  - Run `clang-tidy` against the matching preset compile database (pass `--load=build/<preset>/tools/clang-tidy/custom-style.so` when the custom plugin is built):
    - STM32 / Protocol: `clang-tidy -p build/stm32-host-test <modified_stm32_or_protocol_files>` (use `-p build/stm32-debug --extra-arg=--sysroot=<arm-none-eabi-sysroot>` for `firmware/stm32/src/{hal,osal}`)
    - Jetson / CUDA: `clang-tidy -p build/jetson-host-test <modified_jetson_files>` (`.cu`/`.cuh` files use `clang-format` + Tier 2 `nvcc` compile gate only—no `clang-tidy`; `cuda_core` CPU-reference targets build with `CXX_STANDARD 14`, and `scanner_app`/tests include `cuda_core/include` as `SYSTEM` so `cuda_core_api.h` is linted under `cuda_core`'s C++14 config)
  - Zero `clang-tidy` warnings are required (`WarningsAsErrors: "*"`). `// NOLINT` (as well as `NOLINTNEXTLINE` / `NOLINTBEGIN`) is forbidden unless it names the specific check(s) and includes a brief technical justification.
  - `CMakePresets.json` host presets (`stm32-host-test`, `jetson-host-test`) and `stm32-debug` must set `CMAKE_EXPORT_COMPILE_COMMANDS=ON` and `"binaryDir": "${sourceDir}/build/${presetName}"`.

## 5. Git & Branching Workflow
- `develop` is the default integration branch; `main` holds tagged production releases only.
- **No direct commits** to `main` or `develop` (enforced by GitHub branch rules).
- Every new feature or fix must be developed on a dedicated branch (`feature/<name>` or `fix/<name>`) branched from `develop` and merged back into `develop` via a Pull Request.
- Releases are cut on a `release/vX.Y.Z` branch created from `develop`, tagged (`vX.Y.Z`), and merged into `main` (and back-merged into `develop` if release fixes were added) via Pull Request. PRs into `main` are enforced by the `enforce-release-to-main` GitHub Actions required status check, which requires a `release/vX.Y.Z` head branch with a matching `vX.Y.Z` git tag pointing to the PR head commit.