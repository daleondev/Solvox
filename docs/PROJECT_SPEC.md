# Project Specification: Autonomous 3D Scanning & CAD Inspection Station (Project "Solvox")

## 1. Project Goal & Value Proposition

Development of a standalone desktop 3D scanning and reverse-engineering station based on existing hardware (NVIDIA Jetson Nano module + Intel RealSense D415) and a custom-designed 4-layer carrier PCB with an integrated real-time motion controller (STM32G431).

### Core Use Cases

1. **Reverse Engineering:** Automated 360° multi-angle scanning with export as a watertight, dimensionally accurate 3D mesh (STL/OBJ/PLY), including base closure:
   * **v1 Precision Mode:** Objects **≤ 20 cm** at **0.3–0.5 mm** target accuracy (20–25 cm working distance with D415 Disparity Shift, temporal averaging, and TSDF fusion).
   * **Extended Mode (optional):** 2-position manual camera mount for larger objects (up to ~45 cm) at **~1.0 mm** accuracy.
2. **CAD-to-Scan Quality Control:** Loading a reference CAD model (STL), scanning a physical part (e.g., a 3D print), performing CAD-to-scan alignment (coarse alignment + ICP refinement), and computing a 3D deviation heatmap (nominal vs. actual comparison in mm).

### Desired End-Result Visual

![Solvox desired end-result visual](goal.jpeg)

## 2. System Architecture & Hardware Baseline

### 2.1 System Topology

```text
+--------------------------------------------------------------------------------+
|                    Custom 4-Layer Carrier PCB (12 V DC)                        |
|                                                                                |
|                            +----------------------+   PCIE0 (x4)  +-------+    |
|                            | Jetson Nano (P3448)  +-------------->| M.2   |    |
|  +------------------+      | 4 GB Shared RAM      |               | NVMe  |    |
|  | USB-C Debug Port |UART2 | 128 Maxwell CUDA     |   USB 3.0     +-------+    |
|  | (Dual USB-UART)  |<---->| Yocto Linux (R32.7)  +--------------> RealSense   |
|  +--------+---------+      +----------+-----------+                  D415      |
|           |                           | SPI0 (Master, 1.8V<->3.3V) + IRQ GPIO  |
|           | Debug CLI                 v                                        |
|           | UART           +----------------------+   STEP/DIR/UART            |
|           +<-------------->| STM32G431 (170 MHz)  +--------------> 2x TMC2209  |
|                            | FreeRTOS C++20       +--------------> Encoder     |
|                            | (SPI Slave DMA, UI)  +--------------> LED-PWM     |
|                            +----------------------+   I2C/GPIO   > OLED/Dial   |
+--------------------------------------------------------------------------------+
```

### 2.2 Hardware Components & Hard Constraints

* **Compute Module (existing):** NVIDIA Jetson Nano DevKit Module (`P3448-0000`, 4 GB LPDDR4 Shared Memory, 128-Core Maxwell GPU).
  * **CRITICAL:** The microSD slot on the module is defective. Booting MUST occur via **U-Boot in internal QSPI NOR flash -> M.2 NVMe SSD** (hardware-proven on stock L4T R32.7.6; see `docs/jetson_bringup.md`).
* **3D Sensor (existing):** Intel RealSense D415.
  * Connected to the native USB 3.0 port on the carrier PCB.
  * Uses *Advanced Mode* (**Disparity Shift**) for close-range scanning (20–25 cm working distance for **v1 Precision Mode**, objects ≤ 20 cm); an optional 2-position manual camera mount supports **Extended Mode** (objects up to ~45 cm at ~1.0 mm accuracy).
  * **Stop-and-Go scanning workflow** (mandatory due to the D415 rolling shutter): no hardware frame sync is required—after receiving `MOTION_READY`, the Jetson discards frames arriving before `MOTION_READY` + 1 exposure interval.
* **Real-Time MCU:** `STM32G431CBT6` (LQFP48) or `STM32G431CBU6` (UFQFPN48), Cortex-M4F @ 170 MHz (**128 KB Flash, 32 KB SRAM**).
  * Remains **always-on** on the carrier PCB to handle the physical power button and coordinate clean-shutdown signaling with the Jetson before power cut (protecting the NVMe filesystem).
  * Supports **in-system firmware updates**: Jetson GPIO lines drive STM32 `NRST`/`BOOT0` (level-shifted) to invoke the built-in STM32 ROM bootloader for field updates.
* **Custom 4-Layer Carrier PCB (KiCad):**
  * **Single-Supply:** 12 V DC main input (feeds 5 V / 5 A buck for Jetson, 3.3 V / 3 A buck for M.2 NVMe, 12 V motor rail for TMC2209, 5 V LED rail, always-on 3.3 V MCU rail).
  * **Power Sequencing & Board Management:** A dedicated **hardware power sequencer** enforces strict *NVIDIA Jetson Nano Product Design Guide* rail timing (`POWER_EN`, `SYS_RESET*`, `CARRIER_PWR_ON`, `MOD_SLEEP*`, back-powering protection so carrier rails including M.2 3.3 V only enable after `CARRIER_PWR_ON`). The always-on STM32G431 handles the physical power button and clean-shutdown handshake with the Jetson before de-asserting power.
  * **M.2 Key-M Slot:** Routed to `PCIE0` (4 Lanes Gen2, $85\,\Omega$ differential impedance, 100 nF AC coupling capacitors on `TX0..3`).
  * **Flashing & Recovery:** USB port on `USB0` (Device Mode) + `FORCE_RECOVERY*` button (`FC_REC`) for flashing the QSPI NOR flash.
  * **Dual-Channel USB-C Debug Console:**
    * Dedicated USB 2.0 Type-C receptacle (`5.1 kΩ` pulldowns on `CC1`/`CC2`, ESD protection e.g. `USBLC6-2SC6`), powered strictly from USB `VBUS` (isolated from the carrier 5 V / 12 V rails so host serial terminals stay alive across Solvox power cycles and capture full U-Boot logs).
    * Dual-channel USB-to-UART bridge (e.g., `CP2105` or `CH342F`) exposing two simultaneous host serial ports: Channel 0 -> Jetson Nano `UART2` console (SO-DIMM pins 236 `TXD` / 238 `RXD` for U-Boot & Linux) and Channel 1 -> STM32G431 Debug CLI UART (separate from the TMC2209 single-wire UART), allowing instant switching or side-by-side live logging.
    * Unidirectional dual-supply `Ioff`-protected level shifters (`2x TXU0202` or `SN74AXC2T245`) on both UART links—Jetson side (`1.8 V` gated by `CARRIER_PWR_ON` <-> USB-UART `3.3 V`) and STM32 side (always-on `3.3 V` <-> USB-UART `3.3 V`)—to guarantee zero back-powering when powered down.
  * **Jetson ↔ STM32 SPI Bus:** `SPI0` (`SCLK`, `MOSI`, `MISO`, `CS0`) + dedicated `DATA_READY` IRQ GPIO (`STM32 -> Jetson`) requires **3 Jetson→STM32 channels** (`SCLK`, `MOSI`, `CS0`) and **2 STM32→Jetson channels** (`MISO`, `DATA_READY`), routed through a **`TXU0304` (3+1) + a 1-channel unidirectional level shifter (e.g., `SN74AXC1T45` / `TXU0101`)** (1.8 V ↔ 3.3 V; strictly unidirectional, never auto-bidirectional `TXB0104`).
  * **Motion & Peripherals:** 2x `TMC2209` (Axis 1: turntable, Axis 2: camera tilt arm; configured via Single-Wire UART, with `STEP` pulses generated by STM32 hardware timers using PWM/DMA bursts rather than per-step CPU interrupts), a **physical hardware E-stop switch cutting TMC2209 motor enable (`EN`) directly in hardware** (SPI `EMERGENCY_STOP` is secondary software protection), limit switches, turntable magnetic/quadrature encoder (tilt axis tracked via homing + step counting unless a second encoder is fitted), PWM MOSFET for diffuse LED lighting, and I2C OLED + rotary encoder / UI buttons.

## 3. Software Domains & Architectural Boundaries

The project consists of **2 target firmware projects** (`firmware/stm32/` and `firmware/jetson/`, organized into 4 software domains) plus 1 shared protocol contract (`firmware/shared/protocol/`). Agents may only cross domain boundaries through the defined interface contracts.

### Domain A: STM32G431 Firmware (`firmware/stm32/`)

* **OS:** **FreeRTOS** + C++20 (static task allocation only: `configSUPPORT_STATIC_ALLOCATION = 1`, `configSUPPORT_DYNAMIC_ALLOCATION = 0`) + STM32 hardware timer PWM/DMA bursts for low-jitter `STEP` pulse generation (not one CPU interrupt per step) and SPI Slave DMA.
* **Hard Embedded Rules:**
  * **Hardware Budget:** **128 KB Flash, 32 KB SRAM** (`STM32G431CBT6`/`CBU6`), including per-task static FreeRTOS stacks.
  * **Compiler Flags:** `-std=c++20 -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -fno-exceptions -fno-rtti -Wall -Wextra -Wconversion -Wdouble-promotion -Werror`.
  * **No Dynamic Memory Allocation (Unconditional):** Zero heap allocation anywhere in `firmware/stm32/` or `firmware/shared/protocol/` (no `new`, `malloc`, `pvPortMalloc`, `std::vector`, `std::string`, `std::function`, etc., even during initialization). Use static FreeRTOS primitives (`xTaskCreateStatic`, `xQueueCreateStatic`), `etl::` (Embedded Template Library), or fixed-size static buffers.
  * **ISR Safety & Concurrency:** No blocking calls, no I/O, and no non-`FromISR` FreeRTOS calls in ISRs. Respect `configMAX_SYSCALL_INTERRUPT_PRIORITY` when calling `*FromISR()` APIs; use `std::atomic` / lock-free SPSC ring buffers or FreeRTOS task notifications/queues for ISR ↔ task synchronization; reserve `volatile` strictly for MMIO hardware registers.
  * **Safety:** Physical E-stop cuts TMC2209 `EN` directly in hardware (SPI `EMERGENCY_STOP` is secondary software protection); hardware watchdog + periodic heartbeat/keepalive timeout (host loss -> immediate controlled motor stop), limit switch monitoring, and `configCHECK_FOR_STACK_OVERFLOW` enabled.
* **Dual-Target Architecture:** Strict separation into `firmware/stm32/src/app/` (platform- and RTOS-independent C++20 logic: motion planner, S-curve profile, protocol parser, state machine), `firmware/stm32/src/osal/` (FreeRTOS OS abstraction layer: static tasks including the low-priority Debug CLI task, queues, timers, synchronization), and `firmware/stm32/src/hal/` (STM32G4 register/LL drivers, SPI Slave DMA, debug UART static DMA ring buffer, timer PWM/DMA steppers, ISRs & startup).
* **Features:**
  * S-curve motion profiles for 2 axes with hardware timer PWM/DMA burst `STEP` generation.
  * Deterministic stop-and-go sequence including configurable settling time (`settle_ms`).
  * Homing sequence, turntable magnetic/quadrature encoder readout (tilt axis tracked via homing + step counting unless a second encoder is fitted), LED brightness control, local status UI (OLED + rotary encoder/buttons), and always-on power-button / clean-shutdown coordination with the Jetson.
  * Lightweight Debug CLI over the dedicated debug UART using a static DMA ring buffer in `src/hal/` and a low-priority static FreeRTOS task in `src/osal/` (zero heap allocation, never blocking motion timers or SPI Slave DMA).

### Domain B: Jetson CUDA Compute Library (`firmware/jetson/cuda_core/`)

* **Toolchain & Target Architecture (CRITICAL):** Because the Jetson Nano is locked to **CUDA 10.2** (L4T R32.7.x) on a **Maxwell** GPU, `nvcc` supports at most **GCC 8 / C++14** and must target **`sm_53`** (`-gencode arch=compute_53,code=sm_53`). Do not use Volta+ warp primitives or C++17/20 constructs.
* **Decoupling & Ownership:** `cuda_core` is built in isolation using `nvcc` + GCC 8 as a static/shared library and exposes exclusively a **session-level `extern "C"` C-ABI** (`create` → `integrate` → `extract_mesh` → `align_and_compare` → `destroy`) in `cuda_core_api.h`, keeping depth filtering and ICP internal. `scanner_app` owns camera-to-turntable calibration and converts encoder angles into the initial `SE(3)` pose; `cuda_core` refines pose via GPU-ICP and owns CAD-to-scan alignment.
* **System-Wide 4 GB Shared RAM Budget (CRITICAL):** The Jetson Nano shares **4 GB unified RAM** across CPU and GPU—and `cudaMalloc` consumes **non-swappable physical RAM**. Budget the entire system (Linux OS, `librealsense2` buffers, TSDF `cudaMalloc` pool, Marching Cubes output, CAD search structure, and Web UI) within 4 GB. Do NOT allocate a dense 3D voxel array!
  * Mandatory: **Voxel Hashing (Sparse TSDF)** with a fixed, configurable `cudaMalloc` pool cap (e.g., **≤ 1.2–1.5 GB**) backed by explicit pool tracking (avoid uncontrolled `cudaMallocManaged` thrashing).
* **CUDA Pipeline Stages:**
  1. Temporal averaging of $N$ depth frames (e.g., $N = 15$) for stationary noise reduction.
  2. Edge-preserving bilateral filter on the averaged depth image.
  3. **Background / turntable volume cropping** prior to TSDF integration (prevents stationary background smearing into ghost geometry).
  4. Point cloud projection + **GPU-ICP (Iterative Closest Point)**, pre-initialized with the `SE(3)` pose provided by `scanner_app`.
  5. TSDF volume integration (Voxel Hashing).
  6. GPU Marching Cubes mesh extraction + **watertight base closure** (hole closing or dual-pose flip-and-merge for the occluded bottom face).
  7. **CAD-to-scan alignment** (coarse alignment + ICP refinement, owned by `cuda_core`) prior to point-cloud/mesh-to-reference-CAD deviation heatmap calculation.

### Domain C: Jetson Scanner Application (`firmware/jetson/scanner_app/`)

* **Toolchain:** Modern **C++20 (GCC 11+)**, linking against `cuda_core` and `librealsense2`.
* **Features:**
  * `librealsense2` wrapper (built with `-DFORCE_RSUSB_BACKEND=ON`, including Advanced Mode configuration for *Disparity Shift*).
  * SPI Master controller (`/dev/spidev0.0` + **`libgpiod` v1 API** edge monitor on `DATA_READY` IRQ—L4T Kernel 4.9 does not support `libgpiod` v2, which requires Linux ≥ 5.10) communicating with the STM32G431.
  * Camera-to-turntable extrinsic calibration ownership: converts turntable/tilt encoder/step angles into the initial `SE(3)` pose handed to `cuda_core`.
  * Master scan state machine (orchestrating STM32 motion -> wait for `DATA_READY` + `MOTION_READY` -> discard frames arriving before `MOTION_READY` + 1 exposure interval -> frame capture -> handoff to `cuda_core`), periodic heartbeat/keepalive, UI button event handling, scan progress/status updates to the STM32 OLED, clean-shutdown request/ack handling, and STM32 ROM bootloader trigger (`NRST`/`BOOT0`) for field firmware updates.
  * Export pipeline (watertight STL, OBJ, PLY) and lightweight local API/Web UI (status, preview, CAD upload for nominal/actual comparison).
  * Runs headless as a `systemd` service.

### Domain D: Jetson Yocto Embedded Linux BSP (`firmware/jetson/yocto/`)

* **Baseline:** Yocto **Kirkstone (4.0 LTS)** + `OE4T/meta-tegra` (`kirkstone-l4t-r32.7.x`), L4T Kernel 4.9, `meta-tegra-contrib` (`gcc8` for `nvcc`).
* **Custom Layer (`meta-solvox`):**
  * **Layer Hygiene:** Never modify upstream layers (`poky`, `meta-tegra`, etc.) directly; all customizations must live in `firmware/jetson/yocto/meta-solvox/` via `.bbappend` files and custom recipes.
  * **Custom Machine & Bootloader Pinmux:** Running `P3448-0000` on a custom carrier requires a **custom Yocto machine definition + bootloader pinmux configuration** (for `SPI0`, `DATA_READY` GPIO, `PCIE0`), not just a `.dts` edit.
  * Custom **Device Tree (`.dts`)**: Enables `PCIE0` x4 for M.2 Key-M NVMe, enables `SPI0` (`spidev0.0`) + `DATA_READY` GPIO for STM32 communication, disables unused DevKit peripherals (DisplayPort, CSI, USB hub), configures USB 3.0 & USB 2.0 ports.
  * U-Boot configuration with `nvme` as primary `boot_target` (distro-boot via `extlinux.conf`, with custom DTB flashed to QSPI or explicitly referenced via `FDT`).
  * Recipes for `librealsense2` (RSUSB), `libgpiod` v1, `cuda_core`, `scanner_app`, and optional read-only rootfs with a separate data partition for scans.

## 4. Interface Contracts

### 4.1 Communication Protocol: Jetson <-> STM32 (`firmware/shared/protocol/`)

* **Transport:** Full-duplex **SPI** (`SPI0` / `/dev/spidev0.0`: Jetson Nano = Master @ 1.8 V, STM32G431 = DMA Slave @ 3.3 V via `TXU0304` + 1-channel unidirectional level shifter) + dedicated **`DATA_READY` IRQ GPIO** (`STM32 -> Jetson`, monitored via **`libgpiod` v1 API**) to signal asynchronous events (`MOTION_READY`, UI buttons, faults, shutdown requests) without continuous polling.
* **Next-Transfer SPI Slave Reply Semantics:** Because the STM32 operates as a DMA SPI Slave, its reply to a master command or asynchronous event is preloaded into the TX DMA buffer and clocked out on the **next** master SPI transfer (initiated when `DATA_READY` asserts or via a follow-up transfer).
* **Framing & Wire Format:** CS-framed **fixed-size binary SPI DMA frames** (e.g., 64 B MTU; no COBS required) with **CRC-16-CCITT** checksum, sequence number, explicit `ACK`/`NACK`, **little-endian** wire encoding, and explicit byte-level serialization/deserialization (never cast raw byte buffers to `#pragma pack` structs).
* **Header-Only Definition:** Shared C++20 header in `firmware/shared/protocol/messages.hpp` (used by both Jetson and STM32, 100% host-testable).
* **Core Messages:**
  * Jetson -> STM32: `PROTOCOL_VERSION` handshake, `PING` / periodic heartbeat-keepalive (for STM32 host-loss timeout), `HOME_ALL`, `MOVE_TO(turntable_mdeg, tilt_mdeg, settle_ms)`, `SET_LED(pwm_0_1000)`, `EMERGENCY_STOP` (software secondary protection), `GET_STATUS`, scan progress/status display updates (for STM32 OLED), clean-shutdown acknowledgement.
  * STM32 -> Jetson: `PROTOCOL_VERSION` reply, `ACK`, `NACK(error_code)`, `MOTION_READY(actual_turntable_mdeg, actual_tilt_mdeg)`, `STATUS(state, fault_flags, temp_c)`, UI button events, clean-shutdown request.

### 4.2 ABI Boundary: `scanner_app` (C++20) <-> `cuda_core` (CUDA 10.2 / C++14)

* **Session-Level C-ABI:** Pure `extern "C"` interface (`cuda_core_api.h`) valid across **C11, C++14, and C++20** (`#ifdef __cplusplus extern "C" { #endif`, `<stdint.h>`, `<stddef.h>`), exposing coarse session operations (**`create` → `integrate` → `extract_mesh` → `align_and_compare` → `destroy`**) while keeping filtering, background cropping, and ICP internal. Uses explicit error codes (`svx_status_t`), opaque handles (`svx_tsdf_handle_t`), and flat POD structs (`svx_depth_frame_t`, `svx_pose_se3_t`, `svx_mesh_view_t`).
* **Pose & Calibration Ownership:** `scanner_app` owns camera-to-turntable extrinsic calibration and converts STM32 encoder/step angles into the initial `SE(3)` pose; `cuda_core` refines the pose via GPU-ICP and owns CAD-to-scan alignment.
* **Ownership:** Every handle or buffer allocated by `cuda_core` must have an explicit `svx_*_destroy()` / `svx_*_free()` function—`scanner_app` (GCC 11) must never `free()`/`delete` memory allocated by `cuda_core` (GCC 8).
* No STL types may cross this boundary.

## 5. Proposed Repository Structure (Agentic-Ready)

```text
solvox/
├── .clang-format                  # Repository-wide C/C++/CUDA formatting rules
├── .clang-tidy                    # Root static analysis config (with domain-specific nested overrides)
├── .cmake-format.json             # Repository-wide CMake formatting rules
├── CMakePresets.json              # Root presets: stm32-debug, stm32-release, stm32-host-test, jetson-host-test, jetson-cuda-build
├── .devcontainer/                 # Reproducible build environment (arm-none-eabi, CMake, Ninja, pinned clang-format & clang-tidy)
├── .github/
│   ├── copilot-instructions.md    # Global project rules & verification commands
│   └── agents/                    # embedded-lead, architect, implementer, host-tester, embedded-reviewer
├── tools/
│   └── clang-tidy/                # Custom clang-tidy plugin (custom-style)
├── docs/
│   ├── PROJECT_SPEC.md            # This document
│   ├── goal.jpeg                  # Desired end-result visual
│   ├── jetson_bringup.md          # Verified Jetson P3448-0000 QSPI -> NVMe boot & PCIe signal-integrity notes
│   └── protocol_spec.md           # Detailed bit/byte spec of the Jetson <-> STM32 SPI protocol
├── hardware/                      # KiCad project (4-layer carrier PCB, BOM, Gerber, power-sequencing notes)
└── firmware/
    ├── shared/
    │   └── protocol/              # Header-only fixed-size SPI frames + CRC-16-CCITT + message structs
    ├── stm32/                     # Target 1: STM32G431 FreeRTOS C++20 (static allocation)
    │   ├── src/app/               # Host-testable logic (motion, state machine, parser; no HAL/OSAL/FreeRTOS)
    │   ├── src/osal/              # FreeRTOS abstraction layer (static tasks, queues, timers, sync)
    │   ├── src/hal/               # STM32G4 LL drivers (SPI slave DMA, debug UART DMA, TIM PWM/DMA, TMC2209, OLED), ISRs & startup
    │   └── tests/                 # GoogleTest + GoogleMock host unit tests
    └── jetson/                    # Target 2: NVIDIA Jetson Nano software & Yocto BSP
        ├── cuda_core/             # CUDA 10.2 library (nvcc + GCC 8, sm_53, session C-ABI, CPU reference tests)
        ├── scanner_app/           # C++20 app (librealsense2, spidev + libgpiod v1, calibration, scan orchestrator, export, API)
        ├── yocto/
        │   └── meta-solvox/       # Custom Yocto layer (custom machine + bootloader pinmux, DTS w/ PCIE0 + SPI0, U-Boot, recipes)
        └── tests/                 # Tier 1 CPU-reference + mock camera/motion host tests
```

## 6. Test & Verification Strategy (Agent Obligations)

Every code change made by agents must be automatically verifiable without physical hardware using the root `CMakePresets.json` (plus Dockerized CUDA compile gate and Yocto parse checks where applicable):

1. **`firmware/shared/protocol` & `firmware/stm32/src/app`:** 100% natively compilable on the host (`cmake --build --preset stm32-host-test && ctest --preset stm32-host-test --output-on-failure`) with GoogleTest (fuzzing for fixed-size SPI frames/CRC-16, next-transfer reply semantics, kinematics/ramp tests, fault/heartbeat-timeout/shutdown scenarios).
2. **`firmware/stm32` Cross-Compile:** After every `firmware/stm32` edit, `cmake --build --preset stm32-debug` must succeed cleanly (`-Werror`, verify 128 KB Flash / 32 KB SRAM budget).
3. **`firmware/jetson/cuda_core` & `firmware/jetson/scanner_app` (3-Tier CUDA Verification Strategy):**
   * **Tier 1 (Host automated):** CPU reference implementation compiled and verified on any developer host via `cmake --build --preset jetson-host-test && ctest --preset jetson-host-test --output-on-failure` (synthetic depth images, background/turntable cropping, TSDF/ICP/CAD-alignment/base-closure math, memory-pool limit checks, and `ICamera`/`IMotionController` mocks).
   * **Tier 2 (Compile-only automated):** `nvcc` + GCC 8 (`sm_53`, C++14) compile gate running inside a **CUDA 10.2 Docker container** (e.g., `jetson-cuda-build` preset / Dockerized compile command) to catch CUDA 10.2 / C++14 / `sm_53` regressions before hardware testing.
   * **Tier 3 (On-device manual):** Manual on-Jetson integration, GPU kernel execution, and system-wide 4 GB shared RAM verification.
4. **`firmware/jetson/yocto/meta-solvox`:** Whenever Yocto recipes, machine/pinmux configs, or `.dts` files are modified, run recipe/DTS syntax checks and a `bitbake` parse check.
5. **Formatting & Static Analysis (All Modified C/C++ Files):** Run `clang-format -i` on all modified C/C++/CUDA files (including `.cu`/`.cuh`) and `clang-tidy` against the preset compile database (`build/stm32-host-test`, `build/stm32-debug` with `--extra-arg=--sysroot=<arm-none-eabi-sysroot>` for `src/{hal,osal}`, or `build/jetson-host-test`, loading `custom-style.so` when built). `.cu`/`.cuh` files use `clang-format` + Tier 2 `nvcc` compile gate only (no `clang-tidy`); `cuda_core` CPU-reference targets build with `CXX_STANDARD 14`, and `scanner_app`/tests include `cuda_core/include` as `SYSTEM` so `cuda_core_api.h` is linted under `cuda_core`'s C++14 config. Zero `clang-tidy` warnings are required (`WarningsAsErrors: "*"`), `// NOLINT` suppressions are permitted only when naming specific check(s) with a technical justification, and `CMakePresets.json` must enable `CMAKE_EXPORT_COMPILE_COMMANDS=ON` with `"binaryDir": "${sourceDir}/build/${presetName}"`.

## 7. Project Phases & Milestones (Orchestrator Roadmap)

* **Milestone 1 – Foundation, Protocol & Parallel Jetson Boot Bring-Up:**
  * Repo setup, DevContainer, `CMakePresets.json`, `.github/copilot-instructions.md`.
  * Specification & implementation of `firmware/shared/protocol` including full host tests.
  * **In parallel:** Jetson QSPI → U-Boot → M.2 NVMe boot is **hardware-proven on stock L4T R32.7.6** (`P3448-0000`, Gen2 x4 error-free on a direct M.2 carrier; see `docs/jetson_bringup.md`); remaining bootloader de-risk item is clean QSPI NOR flashing via `USB0` Force Recovery.
* **Milestone 2 – STM32 Firmware (Host-Simulated & on Nucleo-G431RB):**
  * S-curve motion planner, hardware timer PWM/DMA burst `STEP` generation, stop-and-go state machine, TMC2209 UART driver, heartbeat/safety watchdog, power-button & clean-shutdown coordination.
* **Milestone 3 – Yocto BSP & Custom Carrier Bring-Up Prep:**
  * Minimal image with `meta-tegra` (Kirkstone), custom Yocto machine definition + bootloader pinmux configuration (`SPI0`, `DATA_READY` GPIO, `PCIE0`), CUDA 10.2, GCC-8/GCC-11 split, `librealsense2` (RSUSB), `libgpiod` v1, and `meta-tegra` NVMe boot verification via U-Boot distro-boot with pinned QSPI DTB (or explicit `FDT` in `extlinux.conf`).
* **Milestone 4 – CUDA Pipeline, Extrinsic Calibration & Scanner App:**
  * Temporal filtering, background/turntable volume cropping, Voxel Hashing TSDF, **camera-to-turntable extrinsic calibration model** (in `scanner_app`), encoder-assisted GPU-ICP, Marching Cubes + watertight base closure, CAD-to-scan alignment + deviation heatmap, STL/OBJ/PLY export.
* **Milestone 5 – Custom 4-Layer Carrier PCB (KiCad):**
  * Schematic (dedicated hardware power sequencer + always-on STM32 power-button/clean-shutdown, 12 V -> 5 V/3.3 V, M.2 Key-M, USB 3.0, USB0 recovery, dual-UART USB-C debug console with `Ioff`-protected level shifters, `TXU0304` + 1-channel unidirectional level shifter, `NRST`/`BOOT0` STM32 update lines, hardware E-stop on TMC2209 `EN`, STM32G431 + 2x TMC2209), impedance-controlled layout with direct `PCIE0` x4 M.2 routing and no riser cable (Gen2 x4 proven error-free on a direct M.2 carrier), bring-up & machine/pinmux/DTS adaptation (`PCIE0` x4, `SPI0`).
* **Milestone 6 – Full-System Integration & Accuracy Validation:**
  * End-to-end system integration, reference-artifact accuracy measurement (**v1 Precision Mode:** ≤ 20 cm at 0.3–0.5 mm; **Extended Mode:** up to ~45 cm at ~1.0 mm), and Tier 3 on-device system-wide 4 GB RAM verification.