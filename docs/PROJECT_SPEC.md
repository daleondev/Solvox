# Project Specification: Autonomous 3D Scanning & CAD Inspection Station (Project "VoxelBench")

## 1. Project Goal & Value Proposition

Development of a standalone desktop 3D scanning and reverse-engineering station based on existing hardware (NVIDIA Jetson Nano module + Intel RealSense D415) and a custom-designed 4-layer carrier PCB with an integrated real-time motion controller (STM32G431).

### Core Use Cases

1. **Reverse Engineering:** Automated 360° multi-angle scanning of objects (approx. 5–45 cm) with export as a watertight, dimensionally accurate 3D mesh (STL/OBJ/PLY). Target accuracy via temporal averaging and TSDF fusion: **approx. 0.3–0.5 mm**.
2. **CAD-to-Scan Quality Control:** Loading a reference CAD model (STL), scanning a physical part (e.g., a 3D print), and computing a 3D deviation heatmap (nominal vs. actual comparison in mm).

## 2. System Architecture & Hardware Baseline

### 2.1 System Topology

```text
                  +----------------------------------------------------+
                  |         Custom 4-Layer Carrier PCB (12 V DC)       |
                  |                                                    |
                  |  +----------------------+   PCIE0 (x4)  +-------+  |
                  |  | Jetson Nano (P3448)  +-------------->| M.2   |  |
                  |  | 4 GB Shared RAM      |               | NVMe  |  |
                  |  | 128 Maxwell CUDA     |   USB 3.0     +-------+  |
                  |  | Yocto Linux (R32.7)  +--------------> RealSense |
                  |  +----------+-----------+                  D415    |
                  |             | SPI0 (Master, 1.8V<->3.3V) + IRQ GPIO|
                  |             v                                      |
                  |  +----------------------+   STEP/DIR/UART          |
                  |  | STM32G431 (170 MHz)  +--------------> 2x TMC2209|
                  |  | FreeRTOS C++20       +--------------> Encoder   |
                  |  | (SPI Slave DMA, UI)  +--------------> LED-PWM   |
                  |  +----------------------+   I2C/GPIO   > OLED/Dial |
                  +----------------------------------------------------+
```

### 2.2 Hardware Components & Hard Constraints

* **Compute Module (existing):** NVIDIA Jetson Nano DevKit Module (`P3448-0000`, 4 GB LPDDR4 Shared Memory, 128-Core Maxwell GPU).
  * **CRITICAL:** The microSD slot on the module is defective. Booting MUST occur via **U-Boot in internal QSPI NOR flash -> M.2 NVMe SSD**.
* **3D Sensor (existing):** Intel RealSense D415.
  * Connected to the native USB 3.0 port on the carrier PCB.
  * Uses *Advanced Mode* (**Disparity Shift**) for close-range scanning (approx. 20–25 cm).
  * **Stop-and-Go scanning workflow** (mandatory due to the D415 rolling shutter).
  * Optional hardware sync (D415 Pin 5) routed to an STM32 GPIO.
* **Real-Time MCU:** `STM32G431CBT6` (LQFP48) or `STM32G431CBU6` (UFQFPN48), Cortex-M4F @ 170 MHz (**128 KB Flash, 32 KB SRAM**).
* **Custom 4-Layer Carrier PCB (KiCad):**
  * **Single-Supply:** 12 V DC main input (feeds 5 V / 5 A buck for Jetson, 3.3 V / 3 A buck for M.2 NVMe, 12 V motor rail for TMC2209, 5 V LED rail, 3.3 V MCU rail).
  * **Power Sequencing:** Strict adherence to the *NVIDIA Jetson Nano Product Design Guide* (`POWER_EN`, `SYS_RESET*`, `CARRIER_PWR_ON`, `MOD_SLEEP*`). Carrier rails (including M.2 3.3 V) must only be enabled after `CARRIER_PWR_ON` is asserted (back-powering protection).
  * **M.2 Key-M Slot:** Routed to `PCIE0` (4 Lanes Gen2, $85\,\Omega$ differential impedance, 100 nF AC coupling capacitors on `TX0..3`).
  * **Flashing & Recovery:** USB port on `USB0` (Device Mode) + `FORCE_RECOVERY*` button (`FC_REC`) for flashing the QSPI NOR flash.
  * **Jetson ↔ STM32 SPI Bus:** `SPI0` (`SCLK`, `MOSI`, `MISO`, `CS0`) + dedicated `DATA_READY` IRQ GPIO (`STM32 -> Jetson`), routed through a unidirectional level shifter (e.g., `TXU0304`, 1.8 V ↔ 3.3 V; do not use auto-bidirectional `TXB0104` on SPI clocks).
  * **Motion & Peripherals:** 2x `TMC2209` (Axis 1: turntable, Axis 2: camera tilt arm; configured via Single-Wire UART, pulsed via hardware timer `STEP/DIR`), limit switches, magnetic/quadrature encoder, PWM MOSFET for diffuse LED lighting, I2C OLED + rotary encoder.

## 3. Software Domains & Architectural Boundaries

The project consists of **2 target firmware projects** (`firmware/stm32/` and `firmware/jetson/`, organized into 4 software domains) plus 1 shared protocol contract (`shared/protocol/`). Agents may only cross domain boundaries through the defined interface contracts.

### Domain A: STM32G431 Firmware (`firmware/stm32/`)

* **OS:** **FreeRTOS** + C++20 (static task allocation only: `configSUPPORT_STATIC_ALLOCATION = 1`, `configSUPPORT_DYNAMIC_ALLOCATION = 0`) + hardware timer ISRs for deterministic `STEP` pulsing and SPI Slave DMA.
* **Hard Embedded Rules:**
  * **Hardware Budget:** **128 KB Flash, 32 KB SRAM** (`STM32G431CBT6`/`CBU6`), including per-task static FreeRTOS stacks.
  * **Compiler Flags:** `-std=c++20 -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -fno-exceptions -fno-rtti -Wall -Wextra -Wconversion -Wdouble-promotion -Werror`.
  * **No Dynamic Memory Allocation (Unconditional):** Zero heap allocation anywhere in `firmware/stm32/` or `shared/protocol/` (no `new`, `malloc`, `pvPortMalloc`, `std::vector`, `std::string`, `std::function`, etc., even during initialization). Use static FreeRTOS primitives (`xTaskCreateStatic`, `xQueueCreateStatic`), `etl::` (Embedded Template Library), or fixed-size static buffers.
  * **ISR Safety & Concurrency:** No blocking calls, no I/O, and no non-`FromISR` FreeRTOS calls in ISRs. Respect `configMAX_SYSCALL_INTERRUPT_PRIORITY` when calling `*FromISR()` APIs; use `std::atomic` / lock-free SPSC ring buffers or FreeRTOS task notifications/queues for ISR ↔ task synchronization; reserve `volatile` strictly for MMIO hardware registers.
  * **Safety:** Hardware watchdog + communication timeout (host loss -> immediate controlled motor stop), limit switch monitoring, and `configCHECK_FOR_STACK_OVERFLOW` enabled.
* **Dual-Target Architecture:** Strict separation into `firmware/stm32/src/app/` (platform- and RTOS-independent C++20 logic: motion planner, S-curve profile, protocol parser, state machine), `firmware/stm32/src/osal/` (FreeRTOS OS abstraction layer: static tasks, queues, timers, synchronization), and `firmware/stm32/src/hal/` (STM32G4 register/LL drivers, SPI Slave DMA, ISRs & startup).
* **Features:**
  * S-curve motion profiles for 2 axes.
  * Deterministic stop-and-go sequence including configurable settling time (`settle_ms`).
  * Homing sequence, actual encoder angle readout, LED brightness control, local status UI (OLED + rotary encoder).

### Domain B: Jetson CUDA Compute Library (`firmware/jetson/cuda_core/`)

* **Toolchain & Target Architecture (CRITICAL):** Because the Jetson Nano is locked to **CUDA 10.2** (L4T R32.7.x) on a **Maxwell** GPU, `nvcc` supports at most **GCC 8 / C++14** and must target **`sm_53`** (`-gencode arch=compute_53,code=sm_53`). Do not use Volta+ warp primitives or C++17/20 constructs.
* **Decoupling:** `cuda_core` is built in isolation using `nvcc` + GCC 8 as a static/shared library and exposes exclusively a stable **C-ABI / POD header interface** (`cuda_core_api.h`).
* **Memory Budget (CRITICAL):** The Jetson Nano shares **4 GB RAM** between CPU and GPU. Do NOT allocate a dense 3D voxel array!
  * Mandatory: **Voxel Hashing (Sparse TSDF)** with a fixed, configurable VRAM budget (e.g., max 1.5 GB) backed by explicit `cudaMalloc` pool tracking (avoid uncontrolled `cudaMallocManaged` thrashing).
* **CUDA Kernels:**
  1. Temporal averaging of $N$ depth frames (e.g., $N = 15$) for stationary noise reduction.
  2. Edge-preserving bilateral filter on the averaged depth image.
  3. Point cloud projection + **GPU-ICP (Iterative Closest Point)**, pre-initialized with the exact encoder pose from the STM32.
  4. TSDF volume integration (Voxel Hashing).
  5. GPU Marching Cubes for mesh extraction + point-cloud-to-reference-CAD distance calculation (heatmap).

### Domain C: Jetson Scanner Application (`firmware/jetson/scanner_app/`)

* **Toolchain:** Modern **C++20 (GCC 11+)**, linking against `cuda_core` and `librealsense2`.
* **Features:**
  * `librealsense2` wrapper (built with `-DFORCE_RSUSB_BACKEND=ON`, including Advanced Mode configuration for *Disparity Shift*).
  * SPI Master controller (`/dev/spidev0.0` + `libgpiod` edge monitor on `DATA_READY` IRQ) communicating with the STM32G431.
  * Master scan state machine (orchestrating STM32 motion -> wait for `DATA_READY` + `MOTION_READY` -> frame capture -> handoff to `cuda_core`).
  * Export pipeline (STL, OBJ, PLY) and lightweight local API/Web UI (status, preview, CAD upload for nominal/actual comparison).
  * Runs headless as a `systemd` service.

### Domain D: Jetson Yocto Embedded Linux BSP (`firmware/jetson/yocto/`)

* **Baseline:** Yocto **Kirkstone (4.0 LTS)** + `OE4T/meta-tegra` (`kirkstone-l4t-r32.7.x`), L4T Kernel 4.9, `meta-tegra-contrib` (`gcc8` for `nvcc`).
* **Custom Layer (`meta-voxelbench`):**
  * **Layer Hygiene:** Never modify upstream layers (`poky`, `meta-tegra`, etc.) directly; all customizations must live in `firmware/jetson/yocto/meta-voxelbench/` via `.bbappend` files and custom recipes.
  * Custom **Device Tree (`.dts`)**: Enables `PCIE0` x4 for M.2 Key-M NVMe, enables `SPI0` (`spidev0.0`) + `DATA_READY` GPIO for STM32 communication, disables unused DevKit peripherals (DisplayPort, CSI, USB hub), configures USB 3.0 & USB 2.0 ports.
  * U-Boot configuration with `nvme` as primary `boot_target`.
  * Recipes for `librealsense2` (RSUSB), `cuda_core`, `scanner_app`, and optional read-only rootfs with a separate data partition for scans.

## 4. Interface Contracts

### 4.1 Communication Protocol: Jetson <-> STM32 (`shared/protocol/`)

* **Transport:** Full-duplex **SPI** (`SPI0` / `/dev/spidev0.0`: Jetson Nano = Master @ 1.8 V, STM32G431 = DMA Slave @ 3.3 V via unidirectional level shifter) + dedicated **`DATA_READY` IRQ GPIO** (`STM32 -> Jetson`) to signal asynchronous events (`MOTION_READY`, faults, status) without continuous polling.
* **Framing & Wire Format:** CS-framed **fixed-size binary SPI DMA frames** (e.g., 64 B MTU; no COBS required) with **CRC-16-CCITT** checksum, sequence number, explicit `ACK`/`NACK`, **little-endian** wire encoding, and explicit byte-level serialization/deserialization (never cast raw byte buffers to `#pragma pack` structs).
* **Header-Only Definition:** Shared C++20 header in `shared/protocol/messages.hpp` (used by both Jetson and STM32, 100% host-testable).
* **Core Messages:**
  * Jetson -> STM32: `PING`, `HOME_ALL`, `MOVE_TO(turntable_mdeg, tilt_mdeg, settle_ms)`, `SET_LED(pwm_0_1000)`, `EMERGENCY_STOP`, `GET_STATUS`.
  * STM32 -> Jetson: `ACK`, `NACK(error_code)`, `MOTION_READY(actual_turntable_mdeg, actual_tilt_mdeg, timestamp_us)`, `STATUS(state, fault_flags, temp_c)`.

### 4.2 ABI Boundary: `scanner_app` (C++20) <-> `cuda_core` (CUDA 10.2 / C++14)

* Pure `extern "C"` interface (`cuda_core_api.h`) valid across **C11, C++14, and C++20** (`#ifdef __cplusplus extern "C" { #endif`, `<stdint.h>`, `<stddef.h>`), with explicit error codes (`vb_status_t`), opaque handles (`vb_tsdf_handle_t`), and flat POD structs (`vb_depth_frame_t`, `vb_pose_se3_t`, `vb_mesh_view_t`).
* **Ownership:** Every handle or buffer allocated by `cuda_core` must have an explicit `vb_*_destroy()` / `vb_*_free()` function—`scanner_app` (GCC 11) must never `free()`/`delete` memory allocated by `cuda_core` (GCC 8).
* No STL types may cross this boundary.

## 5. Proposed Repository Structure (Agentic-Ready)

```text
voxelbench/
├── CMakePresets.json              # Root presets: stm32-debug, stm32-release, stm32-host-test, jetson-host-test
├── .devcontainer/                 # Reproducible build environment (arm-none-eabi, CMake, Ninja, clang-tidy)
├── .github/
│   ├── copilot-instructions.md    # Global project rules & verification commands
│   └── agents/                    # embedded-lead, architect, implementer, host-tester, embedded-reviewer
├── docs/
│   ├── PROJECT_SPEC.md            # This document
│   └── protocol_spec.md           # Detailed bit/byte spec of the Jetson <-> STM32 SPI protocol
├── hardware/                      # KiCad project (4-layer carrier PCB, BOM, Gerber, power-sequencing notes)
├── shared/
│   └── protocol/                  # Header-only fixed-size SPI frames + CRC-16-CCITT + message structs
└── firmware/
    ├── stm32/                     # Target 1: STM32G431 FreeRTOS C++20 (static allocation)
    │   ├── src/app/               # Host-testable logic (motion, state machine, parser; no HAL/OSAL/FreeRTOS)
    │   ├── src/osal/              # FreeRTOS abstraction layer (static tasks, queues, timers, sync)
    │   ├── src/hal/               # STM32G4 LL drivers (SPI slave DMA, TIM, TMC2209, OLED), ISRs & startup
    │   └── tests/                 # GoogleTest + GoogleMock host unit tests
    └── jetson/                    # Target 2: NVIDIA Jetson Nano software & Yocto BSP
        ├── cuda_core/             # CUDA 10.2 library (nvcc + GCC 8, sm_53, C-ABI, CPU fallback tests)
        ├── scanner_app/           # C++20 app (librealsense2, spidev + IRQ, scan orchestrator, export, API)
        ├── yocto/
        │   └── meta-voxelbench/   # Custom Yocto layer (DTS w/ PCIE0 + SPI0, U-Boot, image & app recipes)
        └── tests/                 # Synthetic CUDA + mock camera/motion host tests
```

## 6. Test & Verification Strategy (Agent Obligations)

Every code change made by agents must be automatically verifiable on the developer host (without physical hardware) using the root `CMakePresets.json`:

1. **`shared/protocol` & `firmware/stm32/src/app`:** 100% natively compilable on the host (`cmake --build --preset stm32-host-test && ctest --preset stm32-host-test --output-on-failure`) with GoogleTest (fuzzing for fixed-size SPI frames/CRC-16, kinematics/ramp tests, fault/timeout scenarios).
2. **`firmware/stm32` Cross-Compile:** After every `firmware/stm32` edit, `cmake --build --preset stm32-debug` must succeed cleanly (`-Werror`, verify 128 KB Flash / 32 KB SRAM budget).
3. **`firmware/jetson/cuda_core` & `firmware/jetson/scanner_app`:** Verified via `cmake --build --preset jetson-host-test && ctest --preset jetson-host-test --output-on-failure`, including synthetic depth-image generators (e.g., ideal cube/cylinder with artificial noise) for TSDF accuracy and memory consumption (< 1.5 GB), plus mock implementations for `ICamera` (replays recorded `.bag`/depth frames) and `IMotionController` (simulates STM32 SPI + `DATA_READY` handshake).

## 7. Project Phases & Milestones (Orchestrator Roadmap)

* **Milestone 1 – Foundation & Protocol (Software-First, no PCB):**
  * Repo setup, DevContainer, CMakePresets, `.github/copilot-instructions.md`.
  * Specification & implementation of `shared/protocol` including full host tests.
* **Milestone 2 – STM32 Firmware (Host-Simulated & on Nucleo-G431RB):**
  * S-curve motion planner, stop-and-go state machine, TMC2209 UART driver, safety watchdog.
* **Milestone 3 – Yocto BSP & NVMe Boot (on existing DevKit/adapter):**
  * Minimal image with `meta-tegra` (Kirkstone), CUDA 10.2, GCC-8/GCC-11 split, `librealsense2` (RSUSB), NVMe boot verification.
* **Milestone 4 – CUDA Pipeline & Scanner App:**
  * Temporal filtering, Voxel Hashing TSDF, encoder-assisted ICP, Marching Cubes, STL export, CAD deviation heatmap.
* **Milestone 5 – Custom 4-Layer Carrier PCB (KiCad):**
  * Schematic (power sequencing, 12 V -> 5 V/3.3 V, M.2 Key-M, USB 3.0, USB0 recovery, STM32G431 + 2x TMC2209), impedance-controlled layout, bring-up & device tree adaptation (`PCIE0` x4).
* **Milestone 6 – System Integration & Calibration:**
  * Extrinsic calibration (turntable axis <-> D415 camera coordinate system via calibration target), end-to-end accuracy measurement on reference artifacts.