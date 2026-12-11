# Project Specification: Autonomous 3D Scanning & CAD Inspection Station (Project "Solvox")

> **Living document:** This specification is the single source of truth and is refined iteratively. Module internals may evolve freely within a milestone; cross-module contracts and system-level decisions evolve under the controlled process in §8 and are updated here in the same PR. Roadmap: §7.

## 1. Project Goal & Value Proposition

Development of a standalone desktop 3D scanning and reverse-engineering station based on existing hardware (NVIDIA Jetson Nano module + Intel RealSense D415) and a custom-designed 4-layer carrier PCB with an integrated real-time motion controller (STM32G431).

### Core Use Cases

1. **Reverse Engineering:** Automated 360° multi-angle scanning with export as a watertight, dimensionally accurate 3D mesh (STL/OBJ/PLY), including base closure:
   * **v1 Precision Mode:** Objects **≤ 20 cm** at **0.3–0.5 mm** target accuracy (20–25 cm working distance with D415 Disparity Shift, temporal averaging, and TSDF fusion).
   * **Extended Mode (optional):** 2-position manual camera mount for larger objects (up to ~45 cm) at **~1.0 mm** accuracy.
2. **CAD-to-Scan Quality Control:** Loading a reference CAD model (STL), scanning a physical part (e.g., a 3D print), performing CAD-to-scan alignment (coarse alignment + ICP refinement), and computing a 3D deviation heatmap (nominal vs. actual comparison in mm).

### Operator Interaction

Beyond the on-device OLED + rotary encoder UI, all operator interaction (scan control, live status/preview, interactive 3D mesh inspection, reference CAD STL upload, deviation heatmap visualization, STL/OBJ/PLY export) runs in the **Solvox Desktop Client**—a native C++20 **Qt 6 Quick (QML) + Qt Quick 3D** application on the operator PC (Windows/macOS/Linux). It connects either via the Jetson `USB0` USB-C **"PC Link"** (USB Ethernet gadget, device `192.168.55.1`) or via optional **RJ45 Gigabit Ethernet** (`solvox.local`), using the identical `svx::api::client` TCP protocol (§4.3) on both links. There is no on-device web server or Web UI.

### Desired End-Result Visual

![Solvox desired end-result visual](goal.jpeg)

## 2. System Architecture & Hardware Baseline

### 2.1 System Topology

```text
      Operator PC: Solvox Desktop Client (Qt 6 Quick / Quick 3D, C++20) -- svx::api::client, TCP 47800
           | USB-C (RNDIS + CDC-ECM gadget)                 | RJ45 GbE (DHCP / IPv4LL)
           | 192.168.55.1                                   | mDNS solvox.local
+----------|------------------------------------------------|-----------------------------+
|          v      Custom 4-Layer Carrier PCB (12 V DC)       v                             |
|  +------------------+                             +------------------+                 |
|  | USB-C "PC Link"  | USB0 (Device; RCM flashing  | RJ45 MagJack     | MDI0..3 (on-    |
|  | + FC_REC button  |  via FORCE_RECOVERY*)       | (magnetics, LEDs)| module RTL8111) |
|  +--------+---------+                             +--------+---------+                 |
|           +---------------------+    +---------------------+                           |
|                                 v    v                                                 |
|                            +----------------------+   PCIE0 (x4)  +-------+            |
|  +------------------+      | Jetson Nano (P3448)  +-------------->| M.2   |            |
|  | USB-C Debug Port |UART2 | 4 GB Shared RAM      |               | NVMe  |            |
|  | (Dual USB-UART)  |<---->| 128 Maxwell CUDA     |   USB 3.0     +-------+            |
|  +--------+---------+      | Yocto Linux (R32.7)  +--------------> RealSense D415     |
|           |                +----------+-----------+                                    |
|           | Debug CLI                 | SPI0 (Master, 1.8V<->3.3V) + IRQ GPIO          |
|           | UART                      v                                                |
|           |                +----------------------+   STEP/DIR/UART                    |
|           +<-------------->| STM32G431 (170 MHz)  +--------------> 2x TMC2209          |
|                            | FreeRTOS C++20       +--------------> Encoder             |
|                            | (SPI Slave DMA, UI)  +--------------> LED-PWM             |
|                            +----------------------+   I2C/GPIO   > OLED/Dial           |
+----------------------------------------------------------------------------------------+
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
  * **USB0 "PC Link" & Recovery Port (USB-C, USB 2.0, Device-only):** One Type-C receptacle on Jetson `USB0` serves (a) BootROM RCM flashing of the QSPI NOR via the `FORCE_RECOVERY*` button (`FC_REC`) and (b) in normal Yocto operation a ConfigFS **USB Ethernet gadget** (RNDIS + CDC-ECM composite with Microsoft OS descriptors, bridged as `sxbr0` = `192.168.55.1/24`, `systemd-networkd` DHCP server leasing `192.168.55.100–107` without router/DNS) for the Desktop Client. Hardware: UFP/sink-only (`5.1 kΩ` Rd on `CC1`/`CC2`, no PD/VCONN); D+/D− `90 Ω` differential with ≤ 2.5 mm stubs between A6/B6 and A7/B7; low-capacitance USB 2.0 HS ESD (e.g. `TPD2E2U06` / `USBLC6-2SC6`); VBUS used **only** as a sense signal (never tied to carrier rails, ≤ 10 µF, TVS) and fed to the module's USB0 VBUS-detect input through a divider + `Ioff`-protected buffer so a powered host never back-powers an unpowered module; `USB_VBUS_EN0` unused (the port never sources VBUS); no OTG ID pin (device role fixed in DTS). No CDC-ACM function on `USB0`—consoles live exclusively on the Debug USB-C port. Silkscreen: "PC / FLASH".
  * **Gigabit Ethernet (RJ45, optional LAN):** Routes the module's GbE MDI pairs (on-module Realtek `RTL8111` PCIe GbE controller + PHY on Tegra PCIe root port 1 x1, independent of `PCIE0` x4) to an RJ45 MagJack with integrated 1:1 magnetics, Bob Smith termination, and link/activity LEDs driven from the module GbE LED pins via series resistors. `100 Ω` differential MDI pairs with intra-pair length matching, no copper under the magnetics' isolation gap, chassis-ground island with `1 MΩ ∥ 4.7 nF` to GND. No MDIO/PHY strap circuitry on the carrier (PHY is on-module). Verify MDI/LED pinout, LED pin drive levels, and centre-tap scheme against the *Jetson Nano Product Design Guide*.
  * **Dual-Channel USB-C Debug Console:** Strictly separate from the USB0 PC Link (silkscreen: "DEBUG").
    * Dedicated USB 2.0 Type-C receptacle (`5.1 kΩ` pulldowns on `CC1`/`CC2`, ESD protection e.g. `USBLC6-2SC6`), powered strictly from USB `VBUS` (isolated from the carrier 5 V / 12 V rails so host serial terminals stay alive across Solvox power cycles and capture full U-Boot logs).
    * Dual-channel USB-to-UART bridge (e.g., `CP2105` or `CH342F`) exposing two simultaneous host serial ports: Channel 0 -> Jetson Nano `UART2` console (SO-DIMM pins 236 `TXD` / 238 `RXD` for U-Boot & Linux) and Channel 1 -> STM32G431 Debug CLI UART (separate from the TMC2209 single-wire UART), allowing instant switching or side-by-side live logging.
    * Unidirectional dual-supply `Ioff`-protected level shifters (`2x TXU0202` or `SN74AXC2T245`) on both UART links—Jetson side (`1.8 V` gated by `CARRIER_PWR_ON` <-> USB-UART `3.3 V`) and STM32 side (always-on `3.3 V` <-> USB-UART `3.3 V`)—to guarantee zero back-powering when powered down.
  * **Jetson ↔ STM32 SPI Bus:** `SPI0` (`SCLK`, `MOSI`, `MISO`, `CS0`) + dedicated `DATA_READY` IRQ GPIO (`STM32 -> Jetson`) requires **3 Jetson→STM32 channels** (`SCLK`, `MOSI`, `CS0`) and **2 STM32→Jetson channels** (`MISO`, `DATA_READY`), routed through a **`TXU0304` (3+1) + a 1-channel unidirectional level shifter (e.g., `SN74AXC1T45` / `TXU0101`)** (1.8 V ↔ 3.3 V; strictly unidirectional, never auto-bidirectional `TXB0104`).
  * **Motion & Peripherals:** 2x `TMC2209` (Axis 1: turntable, Axis 2: camera tilt arm; configured via Single-Wire UART, with `STEP` pulses generated by STM32 hardware timers using PWM/DMA bursts rather than per-step CPU interrupts), a **physical hardware E-stop switch cutting TMC2209 motor enable (`EN`) directly in hardware** (SPI `EMERGENCY_STOP` is secondary software protection), limit switches, turntable magnetic/quadrature encoder (tilt axis tracked via homing + step counting unless a second encoder is fitted), PWM MOSFET for diffuse LED lighting, and I2C OLED + rotary encoder / UI buttons.

### 2.3 Mechanical & 3D-Printed CAD Architecture (`mechanical/`)

All custom structural, enclosure, platter, and gantry parts are parametrically modeled in **Autodesk Fusion 360** through the Construction Pillar workflow and aligned with `docs/goal.jpeg`. The construction system combines desktop **FDM/FFF 3D printing** with metric fasteners, brass heat-set inserts, ball bearings, and NEMA 17 motion hardware.

* **Main electronics base (`mechanical/cad/enclosure/`):** Multi-panel bolted chassis with vibration-damping feet and rigid M3-insert PCB standoffs. It provides ≥ 3 mm clearance below TMC2209 thermal areas, Jetson heatsink/M.2 2280 headroom, directed intake/exhaust airflow (≥ 5 mm heatsink fin clearance), and indexed cutouts derived from `hardware/exports/carrier_pcb.step` for USB0/"PC / FLASH" plus recessed `FC_REC`, RJ45, 12 V input, and front-accessible dual Debug USB-C.
* **Angled front UI & safety bezel (`mechanical/cad/front_panel/`):** Chamfered bezel containing the I2C OLED, rotary dial/buttons, illuminated Power button, and unobstructed yellow-collared twist-release mushroom E-stop wired in series with TMC2209 `EN`.
* **Turntable & Axis 1 (`mechanical/cad/turntable/`):** Flush low-runout Ø 200 mm platter with centering rings/crosshairs, a preloaded radial/thrust bearing hub isolating ≤ 2.5 kg payload from the shaft, and NEMA 17 plus encoder/homing sensor mounts.
* **Tilt gantry & Axis 2 (`mechanical/cad/tilt_arm/`):** Rear-right dual-bearing curved/truss arm with visible angle scale, ≥ 5:1 backlash-controlled reduction, hard stops, and homing/limit protection; the unloaded/loaded arm must settle inside `settle_ms`.
* **D415 & light head (`mechanical/cad/sensor_head/`):** Zero-play D415 cradle with 1/4"-20 captive screw, anti-rotation pins, full stereo/projector/RGB aperture, passive venting, and a co-mounted diffuse PWM LED ring outside the IR glare cone. **v1 Precision Mode** uses a 200–250 mm optical-center-to-turntable-origin distance; an indexed 2-position **Extended Mode** mount uses 400–500 mm for objects up to ~45 cm.
* **Cable management (`mechanical/cad/cable_management/`):** Base ducts separate motor/12 V from low-level SPI/encoder/I2C conductors. A restrained pivot service loop holds the USB 3.0 SuperSpeed cable at ≥ 30 mm bend radius through full travel.
* **DfAM invariants:** Every printed body fits ≤ 220 × 220 × 220 mm. Load joints use keys/dowels and heat-set bolts, not butt glue. Structural overhangs are ≤ 45°, bridges ≤ 15 mm, and critical bearing/PCB/joint/D415 datum faces are not on support interfaces. Print orientation aligns continuous XY perimeters (≥ 4 walls, 25–40% gyroid/cubic infill) with arm/clevis/cradle bending and clamp paths; no principal load is placed in Z-layer tension. User Parameters control M3 inserts (Ø 4.0 mm bore, ≥ 1.6 mm radial wall, Ø 3.4 mm clearance), M4 inserts (Ø 5.6 mm, ≥ 2.4 mm wall, Ø 4.5 mm clearance), bearing press fits (+0.05..+0.10 mm plus positive axial retention), and Ø 5 mm metal shaft couplers. Use PETG, ASA, or PC-CF with HDT ≥ 75 °C in thermal/structural zones; PLA is forbidden in enclosures, motor mounts, tilt arm, and LED ring.

## 3. Software Domains & Architectural Boundaries

The repository uses a unified `src/` tree with **2 target firmware projects** (`src/firmware/motion/`, `src/firmware/scanner/`), **1 native desktop application** (`src/apps/client/`), and a development-only native simulation application (`src/apps/simulation/`), plus shared interface contracts at `src/firmware/shared/protocol/`, `src/shared/api/client/`, and `src/shared/api/simulation/`. `yocto/meta-solvox/` owns the BSP; top-level `hardware/` owns the KiCad carrier and pinout/STEP contracts; and `mechanical/` owns Fusion 360/FDM design and kinematic/STL contracts. Agents may cross pillar boundaries only through those defined contracts. The contracts themselves may evolve under §8.3; module internals described below are reference designs that may be refined under §8.2.

### Domain A: STM32G431 Motion Firmware (`src/firmware/motion/`)

* **OS:** **FreeRTOS** + C++20 (static task allocation only: `configSUPPORT_STATIC_ALLOCATION = 1`, `configSUPPORT_DYNAMIC_ALLOCATION = 0`) + STM32 hardware timer PWM/DMA bursts for low-jitter `STEP` pulse generation (not one CPU interrupt per step) and SPI Slave DMA.
* **Hard Embedded Rules:**
  * **Hardware Budget:** **128 KB Flash, 32 KB SRAM** (`STM32G431CBT6`/`CBU6`), including per-task static FreeRTOS stacks.
  * **Compiler Flags:** `-std=c++20 -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -fno-exceptions -fno-rtti -Wall -Wextra -Wconversion -Wdouble-promotion -Werror`.
  * **No Dynamic Memory Allocation (Unconditional):** Zero heap allocation anywhere in `src/firmware/motion/` or `src/firmware/shared/protocol/` (no `new`, `malloc`, `pvPortMalloc`, `std::vector`, `std::string`, `std::function`, etc., even during initialization). Use static FreeRTOS primitives (`xTaskCreateStatic`, `xQueueCreateStatic`), `etl::` (Embedded Template Library), or fixed-size static buffers.
  * **ISR Safety & Concurrency:** No blocking calls, no I/O, and no non-`FromISR` FreeRTOS calls in ISRs. Respect `configMAX_SYSCALL_INTERRUPT_PRIORITY` when calling `*FromISR()` APIs; use `std::atomic` / lock-free SPSC ring buffers or FreeRTOS task notifications/queues for ISR ↔ task synchronization; reserve `volatile` strictly for MMIO hardware registers.
  * **Safety:** Physical E-stop cuts TMC2209 `EN` directly in hardware (SPI `EMERGENCY_STOP` is secondary software protection); hardware watchdog + periodic heartbeat/keepalive timeout (host loss -> immediate controlled motor stop), limit switch monitoring, and `configCHECK_FOR_STACK_OVERFLOW` enabled.
* **Dual-Target Architecture & Platform Split:** `src/firmware/motion/` is split into `app/`, `hal/{concepts.hpp,stm32/,desktop/}`, `osal/{concepts.hpp,stm32/,desktop/}`, `linker/`, and `tests/`. The `hal/concepts.hpp` and `osal/concepts.hpp` contracts contain no vendor, RTOS, POSIX, or simulation headers. Each concrete platform is a declaration/implementation seam selected at link time with exactly one `SVX_MOTION_PLATFORM=stm32|desktop` backend, zero heap allocation, and zero virtual dispatch. `app/` contains platform- and RTOS-independent logic (including `FirmwareRunner<Hal, Osal>`, motion planner, state machine, and protocol parser); wiring uses no `#ifdef`. `motion-stm32-*` never compiles desktop or simulation sources, leaving target Flash/SRAM unaffected.
* **Planned Internal Task Communication:** Routine MCU task messaging uses a compile-time static pub/sub bus backed by static FreeRTOS queues created with `xQueueCreateStatic` in `osal/`. Safety-critical E-stop and limit ISR events bypass the bus and route directly through task notifications or atomics.
* **Features:**
  * S-curve motion profiles for 2 axes with hardware timer PWM/DMA burst `STEP` generation.
  * Deterministic stop-and-go sequence including configurable settling time (`settle_ms`).
  * Homing sequence, turntable magnetic/quadrature encoder readout (tilt axis tracked via homing + step counting unless a second encoder is fitted), LED brightness control, local status UI (OLED + rotary encoder/buttons), and always-on power-button / clean-shutdown coordination with the Jetson.
  * Lightweight Debug CLI over the dedicated debug UART using a static DMA ring buffer in `hal/stm32/` (PTY-backed in `hal/desktop/`) and a low-priority static FreeRTOS task in `osal/` (zero heap allocation, never blocking motion timers or SPI Slave DMA).

### Domain B: Jetson CUDA Compute Library (`src/firmware/scanner/cuda_core/`)

* **Toolchain & Target Architecture (CRITICAL):** Because the Jetson Nano is locked to **CUDA 10.2** (L4T R32.7.x) on a **Maxwell** GPU, `nvcc` supports at most **GCC 8 / C++14** and must target **`sm_53`** (`-gencode arch=compute_53,code=sm_53`). Do not use Volta+ warp primitives or C++17/20 constructs.
* **Decoupling & Ownership:** `cuda_core` is built in isolation using `nvcc` + GCC 8 as a static/shared library and exposes exclusively a **session-level `extern "C"` C-ABI** (`create` → `integrate` → `extract_mesh` → `align_and_compare` → `destroy`) in `cuda_core_api.h`, keeping depth filtering and ICP internal. The scanner app owns camera-to-turntable calibration and converts encoder angles into the initial `SE(3)` pose; `cuda_core` refines pose via GPU-ICP and owns CAD-to-scan alignment.
* **System-Wide 4 GB Shared RAM Budget (CRITICAL):** The Jetson Nano shares **4 GB unified RAM** across CPU and GPU—and `cudaMalloc` consumes **non-swappable physical RAM**. Budget the entire system (Linux OS, `librealsense2` buffers, TSDF `cudaMalloc` pool, Marching Cubes output, CAD search structure, and the `desktop_link` TCP server with its bounded socket/bulk buffers) within 4 GB. Do NOT allocate a dense 3D voxel array!
  * Mandatory: **Voxel Hashing (Sparse TSDF)** with a fixed, configurable `cudaMalloc` pool cap (e.g., **≤ 1.2–1.5 GB**) backed by explicit pool tracking (avoid uncontrolled `cudaMallocManaged` thrashing).
* **Desktop GPU SIL Build (supplementary — never replaces Tier 2/Tier 3):** The `cuda-core-desktop` preset compiles the unchanged `.cu` sources with a desktop CUDA toolkit 11.8–12.x (CUDA ≥ 13 is rejected because it drops Maxwell) using `CMAKE_CUDA_ARCHITECTURES=53-virtual` (PTX `compute_53` only, JIT on the desktop GPU, `__CUDA_ARCH__ == 530`), `CUDA_STANDARD 14`, `CUDA_EXTENSIONS OFF`. Rules: no desktop-only `#ifdef` paths in `.cu` files, no CUDA runtime APIs newer than 10.2, no reliance on unified-memory pointer aliasing (explicit copies), identical TSDF pool cap (default 1.2 GiB, hard max 1.5 GiB). The Tier 1 CPU reference is packaged as `svx_cuda_core_cpuref` implementing the identical `cuda_core_api.h` C-ABI; scanner desktop builds consume it for GPU-free SIL.
* **CUDA Pipeline Stages:**
  1. Temporal averaging of $N$ depth frames (e.g., $N = 15$) for stationary noise reduction.
  2. Edge-preserving bilateral filter on the averaged depth image.
  3. **Background / turntable volume cropping** prior to TSDF integration (prevents stationary background smearing into ghost geometry).
  4. Point cloud projection + **GPU-ICP (Iterative Closest Point)**, pre-initialized with the `SE(3)` pose provided by the scanner app.
  5. TSDF volume integration (Voxel Hashing).
  6. GPU Marching Cubes mesh extraction + **watertight base closure** (hole closing or dual-pose flip-and-merge for the occluded bottom face).
  7. **CAD-to-scan alignment** (coarse alignment + ICP refinement, owned by `cuda_core`) prior to point-cloud/mesh-to-reference-CAD deviation heatmap calculation. `align_and_compare` yields a per-vertex float32 signed deviation (mm; NaN = no correspondence) indexed identically to the welded, indexed mesh returned by `extract_mesh`, plus summary statistics (RMS, mean, max, P95, inlier fraction) and the CAD→scan `SE(3)` transform.

### Domain C: Scanner Application (`src/firmware/scanner/`)

* **Toolchain:** Modern **C++20 (GCC 11+)**, linking against `cuda_core` and `librealsense2`.
* **Features:**
  * `librealsense2` wrapper (built with `-DFORCE_RSUSB_BACKEND=ON`, including Advanced Mode configuration for *Disparity Shift*).
  * SPI Master controller (`/dev/spidev0.0` + **`libgpiod` v1 API** edge monitor on `DATA_READY` IRQ—L4T Kernel 4.9 does not support `libgpiod` v2, which requires Linux ≥ 5.10) communicating with the STM32G431.
  * **Platform backends (compile-time `SVX_SCANNER_PLATFORM=jetson|desktop`):** orchestration depends only on `ICamera` (`RealSenseCamera` | desktop simulation camera), `ISpiLink` (`SpidevLink` = `/dev/spidev0.0` + `libgpiod` v1 | `DesktopSpiLink` = `svx::api::simulation` Unix sockets; `transfer()` returns the slave's reply to the *previous* transfer, `dataReadyFd()` mirrors `gpiod_line_event_get_fd()`), and `ISystemControl` (`NRST`/`BOOT0`, power-off) implemented under `platform/{jetson,desktop}/` and wired by `makePlatform()`. `IMotionController` is built on `ISpiLink` and identical on both. Jetson builds never compile `platform/desktop/` or `src/shared/api/simulation/`.
  * Camera-to-turntable extrinsic calibration ownership: converts turntable/tilt encoder/step angles into the initial `SE(3)` pose handed to `cuda_core`.
  * Master scan state machine (orchestrating STM32 motion -> wait for `DATA_READY` + `MOTION_READY` -> discard frames arriving before `MOTION_READY` + 1 exposure interval -> frame capture -> handoff to `cuda_core`), periodic heartbeat/keepalive, UI button event handling, scan progress/status updates to the STM32 OLED, clean-shutdown request/ack handling, and STM32 ROM bootloader trigger (`NRST`/`BOOT0`) for field firmware updates.
  * Export pipeline (watertight STL, OBJ, PLY; PLY optionally carries per-vertex deviation) writing to the NVMe data partition (`/data/exports`, bounded retention).
  * **`desktop_link` server** (`link/`): non-blocking POSIX TCP + `epoll` on port `47800` implementing `svx::api::client` (§4.3) over the `USB0` gadget and GbE—status telemetry (≤ 10 Hz), JPEG preview thumbnails (`libjpeg-turbo`, ≤ 5 fps), scan control under an exclusive control lease, chunked CAD STL upload streamed to `/data/cad`, and chunked mesh/deviation/export downloads streamed from `svx_mesh_view_t`-backed snapshots or files (no full in-memory copies). LAN clients require physical-presence pairing (OLED prompt + button confirm via the STM32); USB clients are implicitly trusted. The trust class is derived from the accepted socket's local address via `--trust-cidr <cidr>=usb|lan` (Jetson: `192.168.55.0/24=usb`, everything else LAN) and endpoints via `--listen <addr:port>`, so the SIL exercises the production classifier on loopback (`127.0.0.1` = USB class, `127.0.0.2` = LAN class). Runs in a dedicated I/O thread that never blocks the SPI/heartbeat or orchestration threads (bounded command queue + latest-value status/preview mailboxes). The desktop client is never a safety channel: client loss only releases the control lease; the STM32 heartbeat stays owned by the scanner app. No Qt and no HTTP/Web server.
  * **Planned Internal Thread Communication:** Scanner threads use bounded thread-safe pub/sub queues and latest-value mailboxes so `desktop_link` traffic never blocks SPI transfers or heartbeats.
  * Runs headless as a `systemd` service.

### Domain D: Jetson Yocto Embedded Linux BSP (`yocto/meta-solvox/`)

* **Baseline:** Yocto **Kirkstone (4.0 LTS)** + `OE4T/meta-tegra` (`kirkstone-l4t-r32.7.x`), L4T Kernel 4.9, `meta-tegra-contrib` (`gcc8` for `nvcc`).
* **Custom Layer (`meta-solvox`):**
  * **Layer Hygiene:** Never modify upstream layers (`poky`, `meta-tegra`, etc.) directly; all customizations must live in `yocto/meta-solvox/` via `.bbappend` files and custom recipes.
  * **Custom Machine & Bootloader Pinmux:** Running `P3448-0000` on a custom carrier requires a **custom Yocto machine definition + bootloader pinmux configuration** (for `SPI0`, `DATA_READY` GPIO, `PCIE0`, USB0 VBUS-detect GPIO; `USB_VBUS_EN0` unused), not just a `.dts` edit.
  * Custom **Device Tree (`.dts`)**: Enables `PCIE0` x4 for M.2 Key-M NVMe, enables `SPI0` (`spidev0.0`) + `DATA_READY` GPIO for STM32 communication, disables unused DevKit peripherals (DisplayPort, CSI, USB hub), configures USB 3.0 & USB 2.0 ports. Enables `xudc@700d0000` with `xusb_padctl` port `usb2-0` in device role (`peripheral`, or `otg` with extcon ID pinned to device; VBUS-detect `extcon-gpio` cable; no `vbus-supply`) and keeps PCIe root port 1 (`pci@2,0`, x1, on-module RTL8111 GbE) enabled alongside `pci@1,0` x4.
  * U-Boot configuration with `nvme` as primary `boot_target` (distro-boot via `extlinux.conf`, with custom DTB flashed to QSPI or explicitly referenced via `FDT`).
  * **PC Link networking:** kernel config fragment via `linux-tegra_%.bbappend` (`CONFIG_USB_GADGET`, `CONFIG_USB_CONFIGFS`, `CONFIG_USB_CONFIGFS_RNDIS`, `CONFIG_USB_CONFIGFS_ECM`, `CONFIG_USB_CONFIGFS_NCM`, `CONFIG_USB_TEGRA_XUDC`, `CONFIG_BRIDGE`, RTL8111 driver `CONFIG_R8168`/`CONFIG_R8169`; verify symbols against the L4T 4.9 tree); `solvox-usb-gadget` recipe (ConfigFS script + `systemd` oneshot unit: RNDIS with MS OS descriptors + CDC-ECM, self-powered, serial-derived MACs); `solvox-network-config` recipe (`systemd-networkd` bridge `sxbr0` = `192.168.55.1/24` with built-in `DHCPServer`, `EmitRouter=no`, `EmitDNS=no`; GbE `.link` pinning `eth0` + `DHCP=ipv4` + IPv4 link-local fallback; `systemd-resolved` `MulticastDNS=no`); `avahi-daemon` (`allow-interfaces=sxbr0,eth0`, `_solvox._tcp` service on 47800). No NetworkManager/connman, no web server.
  * Recipes for `librealsense2` (RSUSB), `libgpiod` v1, `libjpeg-turbo`, `avahi`, prebuilt `cuda_core`, scanner app, and optional read-only rootfs with a separate data partition for scans.

### Domain E: Native Desktop Client (`src/apps/client/`)

* **Toolchain:** C++20 (GCC ≥ 11 / Clang ≥ 15 / MSVC 2022 / AppleClang ≥ 15), **Qt ≥ 6.5 LTS (6.8 LTS recommended)**: Qt Quick (QML), Qt Quick 3D, Qt Quick Controls 2, Qt Network. Licensing: Qt Quick 3D is GPLv3/commercial—the distribution model must be decided before release (LGPL fallback renderer: `QQuickRhiItem`).
* **Strict Decoupling:** Links only `svx::api::client` (`src/shared/api/client/`) and Qt. Never includes or links `cuda_core`, `librealsense2`, `spidev`, `libgpiod`, or anything under `src/firmware/`; the network protocol is the sole boundary.
* **Layering:** `src/core/` (Qt-free, host-testable: client session state machine, mesh assembler with cap/index/CRC validation, vertex normals, deviation statistics, colormap LUT, endpoint policy) → `src/qt/` (thin `QObject`/QML adapters: `DeviceConnection` over `QTcpSocket`, view models, `MeshGeometry`) → `qml/` + `shaders/`.
* **3D Rendering:** Qt Quick 3D `View3D` with a custom `QQuick3DGeometry` (interleaved 32-byte vertex: position, normal, `UV0` = {deviation mm, valid flag}; 32-bit indices; explicit bounds) and a `CustomMaterial` heatmap shader sampling a 256×1 diverging colormap texture with uniform-driven range/tolerance (no buffer re-upload on range changes); NaN deviation renders as "no data" grey; `View3D.pick()` for point deviation probing. Targets ≥ 1 M triangles interactive.
* **Connectivity:** Endpoint order `192.168.55.1:47800` (USB0) → `solvox.local:47800` (mDNS) → manual IP; identical behavior over USB and GbE. LAN pairing via physical-presence confirmation on the device; 128-bit pairing secret persisted per device and authenticated per connection via HMAC-SHA256 challenge-response. A generic `--endpoint host:port` / `SVX_DEVICE_ENDPOINT` override precedes the default order (used by the SIL; the client has no simulator knowledge).
* **Export:** Device-authoritative (`ExportRequest` → bulk file transfer → saved via QML `FileDialog`); the client never re-implements STL/OBJ/PLY writers.
* **Dev Tooling:** `tools/mock_device/` (Qt Network + `svx::api::client`) serves synthetic meshes/heatmaps/status for client development without hardware; full-system integration without hardware uses `src/apps/simulation/`.

### SIL Simulation Tooling (`src/apps/simulation/`, `src/shared/api/simulation/`) — Development Only

`svx_simulation` is a native desktop simulation application: it owns a headless world, launches the independently built `motion-desktop` and `scanner-desktop` binaries, connects them via `svx::api::simulation`, and optionally launches or connects `svx_client`. It runs production motion/scanner logic rather than linking firmware source into the simulation process. Not a product domain; never shipped in Yocto images or the STM32 binary.

* **Dependency direction:** `src/apps/simulation/` → `svx::api::simulation` + optionally `svx::api::client`; `src/firmware/motion/hal/desktop`, `src/firmware/motion/osal/desktop`, and `src/firmware/scanner/platform/desktop` → `svx::api::simulation`; nothing in `src/firmware/motion/app`, concept headers, STM32 backends, `src/firmware/scanner/platform/jetson`, or `src/apps/client/` includes simulation APIs.
* **`hal/desktop` and `osal/desktop` (motion firmware side):** non-FreeRTOS I/O pthread (all signals blocked, `epoll`) → SPSC/atomics → `VirtualNvic` pending mask dispatched from `vApplicationTickHook()` (genuine tick-ISR context, `*FromISR()` only, ≤ 1 tick latency). Steppers use a **command-rate model**: the exact `StepBurst` DMA period table is forwarded to the plant and one `timerfd` fires the burst-complete IRQ (no per-step timers). Encoder, limit switches, E-stop sense, power button, rotary/buttons come from the plant; OLED framebuffer is mirrored; Debug CLI uses a PTY; IWDG expiry → `_exit(70)` (launcher restart). All desktop HAL buffers are static; only libc/pthread internals may allocate.
* **Headless world:** C++20; Embree 4 CPU ray casting, tinyobjloader + STL reader, JSON scenes. Models turntable + tilt axes (2nd-order load compliance → real settling, hard stops, lost steps, latching E-stop cutting `EN`), STL/OBJ targets on a turntable/table/back-wall scene, and a synthetic D415 (calibrated intrinsics, 55 mm baseline, Disparity-Shift valid window, σ_z = z²σ_d/(fB), depth-unit quantization, left invalid band, right-imager occlusion, rolling-shutter row bands, exposure-window motion invalidation, seeded RNG). Ground truth (`gt.jsonl`) is never visible to the scanner process.
* **Optional GUI/control mode:** `svx_simulation` may present a Dear ImGui + GLFW + OpenGL 3.3 view (scene, depth, OLED mirror, fault/power/UI/rotary injection); the same injections remain available from the headless control interface.
* **Simulation launcher/process management:** `svx_simulation` owns ordered startup and shutdown of the independently built `motion-desktop` and `scanner-desktop` binaries and optionally `svx_client`. Its options select scenario, `--sim-link-mode=usb|lan|both` (binds `127.0.0.1:47800` USB class / `127.0.0.2:47800` LAN class), GUI, and seed; the run dir holds all sockets, PTY links, data, and logs.
* **Clock & determinism:** all processes share `CLOCK_MONOTONIC` in real time; models are deterministic (seeded); system-level E2E assertions are event/tolerance-based.
* **Verification role:** SIL ("Tier S") supplements and never replaces Tier 1/2/3; desktop GPU results are not accuracy or RAM evidence for the Jetson.

## 4. Interface Contracts

### 4.1 Communication Protocol: Jetson <-> STM32 (`src/firmware/shared/protocol/`, namespace `svx::firmware::protocol`)

* **Authoritative Contract:** `docs/protocol_spec.md` is the authoritative
  byte-level and state-machine contract for protocol version 1.
* **Transport:** Full-duplex **SPI** (`SPI0` / `/dev/spidev0.0`: Jetson Nano = Master @ 1.8 V, STM32G431 = DMA Slave @ 3.3 V). `SCLK`/`MOSI`/`CS0` plus `MISO` use the `TXU0304` 3+1 allocation; `DATA_READY` uses a separate 1-channel unidirectional level shifter. The dedicated **`DATA_READY` IRQ GPIO** (`STM32 -> Jetson`, monitored via **`libgpiod` v1 API**) signals asynchronous events (`MOTION_READY`, UI buttons, faults, shutdown requests) without continuous polling.
* **Next-Transfer SPI Slave Reply Semantics:** Because the STM32 operates as a DMA SPI Slave, its reply to a master command or asynchronous event is preloaded into the TX DMA buffer and clocked out on the **next** master SPI transfer (initiated when `DATA_READY` asserts or via a follow-up transfer).
* **Framing & Wire Format:** CS-framed **fixed 64-byte binary SPI DMA frames** (fixed MTU, no COBS) with **CRC-16/CCITT-FALSE** checksum, sequence number, explicit `ACK`/`NACK`, **little-endian** wire encoding, and explicit byte-level serialization/deserialization (never cast raw byte buffers to `#pragma pack` structs).
* **Header-Only Definition:** Shared C++20 headers under `src/firmware/shared/protocol/include/` (used by both Jetson and STM32, 100% host-testable, with colocated `tests/`).
* **Core Messages:**
  * Jetson -> STM32: `PROTOCOL_VERSION` handshake, `PING` / periodic heartbeat-keepalive (for STM32 host-loss timeout), `HOME_ALL`, `MOVE_TO(turntable_mdeg, tilt_mdeg, settle_ms)`, `SET_LED(pwm_0_1000)`, `EMERGENCY_STOP` (software secondary protection), `GET_STATUS`, scan progress/status display updates (for STM32 OLED, including PC-link IPv4 addresses and LAN pairing prompt), clean-shutdown acknowledgement.
  * STM32 -> Jetson: `PROTOCOL_VERSION` reply, `ACK`, `NACK(error_code)`, `MOTION_READY(actual_turntable_mdeg, actual_tilt_mdeg)`, `STATUS(state, fault_flags, temp_c)`, UI button events, clean-shutdown request.

### 4.2 ABI Boundary: Scanner App (C++20) <-> `cuda_core` (CUDA 10.2 / C++14)

* **Session-Level C-ABI:** Pure `extern "C"` interface (`cuda_core_api.h`) valid across **C11, C++14, and C++20** (`#ifdef __cplusplus extern "C" { #endif`, `<stdint.h>`, `<stddef.h>`), exposing coarse session operations (**`create` → `integrate` → `extract_mesh` → `align_and_compare` → `destroy`**) while keeping filtering, background cropping, and ICP internal. Uses explicit error codes (`svx_status_t`), opaque handles (`svx_tsdf_handle_t`), and flat POD structs (`svx_depth_frame_t`, `svx_pose_se3_t`, `svx_mesh_view_t`).
* **Pose & Calibration Ownership:** The scanner app owns camera-to-turntable extrinsic calibration and converts STM32 encoder/step angles into the initial `SE(3)` pose; `cuda_core` refines the pose via GPU-ICP and owns CAD-to-scan alignment. The deviation output of `align_and_compare` is index-aligned with the welded mesh from `extract_mesh`; `svx::api::client` v1.0 therefore streams each deviation in the exact same welded-vertex order (`NaN` means no correspondence), with no scanner or client re-mapping.
* **Ownership:** Every handle or buffer allocated by `cuda_core` must have an explicit `svx_*_destroy()` / `svx_*_free()` function—the scanner app (GCC 11+) must never `free()`/`delete` memory allocated by `cuda_core` (GCC 8).
* No STL types may cross this boundary.

### 4.3 Desktop Protocol: PC <-> Jetson (`src/shared/api/client/`, `svx::api::client`)

* **Transport:** Single TCP connection to port `47800` over the `USB0` Ethernet gadget (`192.168.55.1`) or GbE (`solvox.local`). Chosen over gRPC (heavy Yocto/desktop dependency chain, 4 MB message default, ~20–40 MB RSS) and WebSocket (no browser client remains).
* **Framing:** `svx::api::client` v1.0 uses an authoritative 24-byte little-endian header (`magic "SVXD"`, `version_major u16`, `version_minor u16`, `msg_type u16`, `flags u16`, `payload_len u32`, `seq u32`, `crc32c u32`); CRC-32C covers the payload only. Control payloads are ≤ 64 KiB and bulk transfers use `BulkBegin` → `BulkChunk` (≤ 256 KiB total payload) → `BulkEnd(totalCrc32c)` / `BulkCancel`. Per-type caps and caller scratch capacity are checked at byte 24 before any payload allocation; framing/version errors follow the deterministic order in `docs/desktop_api_spec.md`.
* **Header-Only Contract:** `src/shared/api/client/include/svx/api/client/*.hpp` (C++20, Qt-free, OS-free, allocation-free codec; explicit LE byte serialization, never packed-struct casts), compiled by the scanner (GCC 11+) and `src/apps/client/`; byte-level spec in `docs/desktop_api_spec.md`.
* **Versioning:** `Hello`/`HelloAck` exchange `API_VERSION_MAJOR.MINOR`; major mismatch → `Nack(Incompatible)`; minor versions are additive (unknown types → `Nack(Unsupported)`, trailing payload bytes ignored).
* **Sessions, Trust Model & Safety:** Port `47800` is plain TCP intended for direct `USB0` or a **trusted local workshop/lab LAN** (never internet-exposed; full transport encryption/PKI is out of scope for v1). The scanner derives trust from the accepted socket's **local address** via longest-prefix `--trust-cidr` matching (production `192.168.55.0/24=usb`, SIL `127.0.0.1/32=usb` and `127.0.0.2/32=lan`; unmatched is LAN). There are at most four TCP sessions and one exclusive control lease (`Controller`; all others `Observer`); 1 Hz `Ping`/`Pong` and a 5 s inactivity deadline preserve/release the session and lease. USB is implicitly authenticated. LAN uses one device-wide 128-bit pairing secret, rotated on physical re-pair/factory reset: approved `PairingResult` authenticates the current connection and transmits the secret once in cleartext on the trusted LAN; future connections use `AuthResponse` HMAC-SHA256 with the fresh `HelloAck.authNonce`. Client loss never stops the STM32 heartbeat; motion safety remains hardware E-stop + STM32 watchdog.
* **Messages:** Session/control (`Hello`, `HelloAck`, `PairingRequest`, `PairingResult`, `AuthResponse`, `AuthResult`, `Ping`, `Pong`, `AcquireControl`/`ReleaseControl`, `StartScan(ScanParams)`, `AbortScan`, `HomeAll`, `SetLed`, `RunCompare(meshId, cadId)`, `SubscribePreview`, `CadUploadBegin`, `MeshDownloadRequest`, `ExportRequest(format, withDeviation)`, `ShutdownNotice`, `Nack`); Device → PC telemetry (`Status`, `PreviewFrame` (JPEG), `Event`, `ScanResult`, `CompareResult(CompareStats)`, `CadUploadResult`); both-direction streaming (`BulkBegin`, `BulkChunk`, `BulkEnd`, `BulkCancel`).
* **Mesh Wire Format:** `MeshDescriptor` (48 B; vertex/triangle counts ≤ 2 M / 4 M, attribute mask, bbox in mm) followed by sections: positions `f32×3`, indices `u32×3`, deviation `f32` (`NaN` = no correspondence), with every triangle index strictly `< vertexCount`. Deviation remains 1:1 aligned with welded CUDA mesh vertices. Normals are computed client-side.
* **Bounded Memory:** Sender pulls chunks only when the socket is writable (`SO_SNDBUF` 256 KiB); control/telemetry frames are prioritized between bulk chunks; aggregate server-side link buffers remain ≤ 32 MiB across at most four sessions, with one upload and one download active per connection. STL-only CAD uploads stream to NVMe (≤ 100 MiB) and exports are ≤ 256 MiB.

### 4.4 SIL IPC Contract (`src/shared/api/simulation/`, `svx::api::simulation`, development only)

* Header-only C++20, OS-free, allocation-free, exception-free codec (compiles under STM32 host flags); explicit LE serialization; 16-byte header (`"SVXS"`, `u16 versionMajor`, `u16 type`, `u32 payloadLength`, `u32 seq`); datagrams ≤ 4096 B; `Hello` version handshake per socket (major mismatch → close).
* Transport: `AF_UNIX SOCK_SEQPACKET` sockets in the run dir. `spi0.sock` (`motion-desktop` server): one datagram = one CS frame (`SpiTransfer` → `SpiTransferReply`), reply = TX shadow buffer published before CS assert (**next-transfer semantics**); dead slave ⇒ master returns all-`0xFF` MISO; wrong lengths model DMA framing faults. `drdy.sock`: `GpioEdge{level, rising, tNs}` (+ current level on connect). `plant.sock` (world server): `StepBurst`, `StepStop`, `OutputState`, `OledFrame` ↔ `InputState`, `FaultInject`. `cam.sock`: `CameraOpen`/`CameraConfig` ↔ `CameraOpened` (+ `memfd` ring via `SCM_RIGHTS`) and `FrameReady{slot, frameId, gen}` (seqlock slot header, drop on overwrite). `control.sock`: injection, scene, subscriptions, ground truth.

### 4.5 Cross-Discipline Hardware & Mechanical Contracts

These versioned producer-owned artifacts are the only allowed hardware/mechanical cross-pillar boundaries:

| Contract file / artifact | Producer → consumer(s) | Version identifier | Authoritative contents |
| :--- | :--- | :--- | :--- |
| `hardware/contracts/pinout_contract.md` | `hardware/` → STM32 HAL and `yocto/meta-solvox/` | `PCB_PINOUT_CONTRACT_VERSION` (coupled to PCB revision, initially Rev A / v1.0) | STM32 timer-PWM/DMA `STEP`, SPI DMA slave, `DATA_READY`, UART, encoder, limits, OLED/I2C, rotary/power/E-stop; Jetson `SPI0`, `DATA_READY`, `NRST`/`BOOT0`, USB0 VBUS detect, `PCIE0`, and `UART2` assignments. |
| `hardware/exports/carrier_pcb.step` + `carrier_pcb_outline.dxf` | `hardware/` → `mechanical/` | `PCB_MECH_CONTRACT_VERSION` (coupled to PCB revision, initially Rev A / v1.0) | Board/tall-component envelope, M3 mounting holes in PCB datum, external port cutouts, top/bottom and thermal keep-outs, and connector datums. |
| `mechanical/contracts/kinematics_contract.json` + `mechanical/exports/*.stl` / `solvox_rig.step` | `mechanical/` → `src/apps/simulation/` and `src/firmware/scanner/` | `CAD_KINEMATICS_CONTRACT_VERSION` (`MAJOR.MINOR`, initially 1.0) | Right-handed world frame at platter top-center (`+Z` up); nominal `world_T_turntable`, `world_T_tilt_pivot`, and `tilt_pivot_T_d415_depth` in both modes; limits, homing angles, ratios, mass/inertia, crop bounds, and watertight visualization meshes. |

Cross-pillar consumers do not edit producer artifacts and do not add KiCad/Fusion 360 build dependencies. A contract change requires a producer-led, single-writer change with synchronized revisions, consumers/tests, `PROJECT_SPEC.md` and §8.4 updates, and human-PM coordination.

## 5. Proposed Repository Structure (Agentic-Ready)

```text
solvox/
├── .clang-format                  # Repository-wide C/C++/CUDA formatting rules
├── .clang-tidy                    # Root static analysis config (with domain-specific nested overrides)
├── .cmake-format.json             # Repository-wide CMake formatting rules
├── CMakePresets.json              # Orthogonal SVX_TARGET/platform/test matrix (tools, motion, scanner, CUDA, client, simulation)
├── .devcontainer/                 # Reproducible build environment = CI image (arm-none-eabi, CMake, Ninja, GCC 11, pinned clang-format & clang-tidy, GoogleTest/GoogleMock)
├── .github/
│   ├── copilot-instructions.md    # Global project rules & verification commands across all 3 pillars
│   ├── workflows/                 # ci.yml (preset build/test, format/tidy, decoupling/SIL grep gates, Tier 2 Docker), branch-policy.yml
│   ├── skills/                    # Repository-local Copilot Agent Skills (solvox-devcontainer, solvox-gitflow, solvox-github-tracking)
│   └── agents/                    # 13 flat agents in 3 pillars:
│                                  # Software: software-{lead,architect,developer,tester,reviewer}
│                                  # Hardware: hardware-lead, pcb-{architect,layouter,reviewer}
│                                  # Construction: construction-lead, cad-{architect,drafter,reviewer}
├── tools/
│   ├── clang-tidy/                # Built once by tools preset -> build/tools/tools/clang-tidy/custom-style.so
│   └── mock_device/               # Qt-based mock Solvox device server for client development
├── scripts/                       # Reproducible devcontainer, formatting, preset, and verification entry points
├── docs/
│   ├── PROJECT_SPEC.md            # This document
│   ├── goal.jpeg                  # Desired end-result visual
│   ├── jetson_bringup.md          # Verified Jetson P3448-0000 QSPI -> NVMe boot & PCIe signal-integrity notes
│   ├── protocol_spec.md           # Detailed bit/byte spec of the Jetson <-> STM32 SPI protocol
│   └── desktop_api_spec.md        # Byte-level spec of the PC <-> Jetson desktop_api TCP protocol
├── hardware/                      # Hardware Pillar: KiCad 4-layer carrier PCB
│   ├── contracts/                 # Versioned pinout_contract.md
│   ├── exports/                   # carrier_pcb.step, outline DXF, BOM, Gerbers
│   └── reports/                   # kicad-cli ERC/DRC, stackup, impedance, bring-up reports
├── mechanical/                    # Construction Pillar: Fusion 360 MCP / 3D-printed CAD
│   ├── cad/                       # Enclosure, front panel, turntable, tilt arm, sensor head
│   ├── contracts/                 # Versioned kinematics_contract.json
│   ├── exports/                   # STL scene assets, solvox_rig.step, mechanical_bom.csv
│   ├── reports/                   # cad_verification.json interference/DfAM report
│   └── docs/                      # Print, assembly, and fit bring-up records
├── src/                           # Software Pillar
│   ├── firmware/
│   │   ├── motion/                # motion-stm32 / motion-desktop; zero-heap embedded app
│   │   │   ├── app/
│   │   │   ├── hal/{concepts.hpp,stm32/,desktop/}
│   │   │   ├── osal/{concepts.hpp,stm32/,desktop/}
│   │   │   ├── linker/
│   │   │   └── tests/
│   │   ├── scanner/               # scanner-jetson / scanner-desktop
│   │   │   ├── cuda_core/         # CUDA 10.2/GCC 8/C++14/sm_53; prebuilt for Jetson + cpuref
│   │   │   ├── platform/{jetson,desktop}/
│   │   │   ├── link/
│   │   │   └── tests/
│   │   └── shared/protocol/       # svx::firmware::protocol, fixed-size SPI codec + tests
│   ├── apps/
│   │   ├── client/                # svx_client: core/, qt/, qml/, shaders/, tests/
│   │   └── simulation/            # svx_simulation: native desktop app/headless world + tests
│   └── shared/api/
│       ├── client/                # svx::api::client, allocation-free TCP codec + tests
│       └── simulation/            # svx::api::simulation, allocation-free SIL IPC + tests
└── yocto/
    └── meta-solvox/               # Custom machine/pinmux, DTS, bbappends, recipes, networking
```

### 5.1 Orthogonal CMake Preset Matrix

`CMakePresets.json` is orthogonal over `SVX_TARGET` and, where applicable,
`SVX_MOTION_PLATFORM`, `SVX_SCANNER_PLATFORM`, and `SVX_BUILD_TESTS`. No old
simulator/device-specific preset aliases are used; the build directory remains
`build/${presetName}`, and all compile-capable presets export
`compile_commands.json`.

| Preset | Target/platform role |
| :--- | :--- |
| `tools` | Builds host tooling once, including `build/tools/tools/clang-tidy/custom-style.so` |
| `motion-stm32-debug`, `motion-stm32-release` | `SVX_TARGET=motion`, `SVX_MOTION_PLATFORM=stm32` with ARM GCC |
| `motion-desktop-debug`, `motion-desktop-release` | `SVX_TARGET=motion`, `SVX_MOTION_PLATFORM=desktop`; independently runnable motion firmware |
| `scanner-jetson-debug`, `scanner-jetson-release` | `SVX_TARGET=scanner`, `SVX_SCANNER_PLATFORM=jetson`; GCC 11+ consumes prebuilt `cuda_core` |
| `scanner-desktop-debug`, `scanner-desktop-release` | `SVX_TARGET=scanner`, `SVX_SCANNER_PLATFORM=desktop`; consumes `svx_cuda_core_cpuref` |
| `cuda-core-jetson` | Aarch64 CUDA 10.2 / GCC 8 / C++14 / `sm_53` production archive, installed for `scanner-jetson` and Tier 3 |
| `cuda-core-jetson-check` | Tier 2 x86_64 Docker CUDA 10.2 / GCC 8 / C++14 / `sm_53` compile-only gate; no install |
| `cuda-core-desktop` | Manual desktop GPU SIL, CUDA 11.8–12.x / C++14 / `53-virtual` |
| `client-debug`, `client-release` | `SVX_TARGET=client`, `svx_client`, Qt ≥ 6.5 for the Qt layer; core/API tests remain headless |
| `simulation-debug`, `simulation-release` | `SVX_TARGET=simulation`, native `svx_simulation` + headless world |

`SVX_BUILD_TESTS` selects colocated tests without changing the target identity;
the debug presets may enable them for CI, while release and CUDA prebuild
presets remain production-oriented. CUDA is never rebuilt by
`scanner-jetson-*`: `cuda-core-jetson` produces and installs the
GCC-8/CUDA-10.2 aarch64 artifact, and the GCC 11+ scanner links to that stable C
ABI. `cuda-core-jetson-check` is the separate x86_64 Tier 2 compile-only preset;
it must not install an archive. The desktop scanner uses
`svx_cuda_core_cpuref`, while `cuda-core-desktop` is an optional manual GPU
cross-check. `scanner-jetson-*` must run in a Yocto SDK environment (with
`CC`/`CXX` populated) and consume an aarch64 CUDA artifact through
`SVX_PREBUILT_CUDA_CORE_DIR`. That directory must use the install layout
`include/cuda_core_api.h` and `lib/libsvx_cuda_core.a`; the imported
`svx_cuda_core` target is the production-archive role. In M1 both that target
and `svx_cuda_core_cpuref` are compiled from the CPU-stub placeholder
`cuda_core_cpuref_stub.cpp`; the real CUDA `.cu` implementation is introduced
in M5/M6.

The CUDA 10.2 Jetson toolchain is compile-compatible only with GCC 8, C++14,
and `sm_53`; CUDA 10.3 through 11.7 is rejected rather than treated as either a
Jetson or desktop CUDA toolchain. Tier 2 `cuda-core-jetson-check` runs
compile-only in the x86_64 CUDA 10.2 container and therefore explicitly opts in with
`SVX_ALLOW_HOST_ARCH_CUDA_COMPILE_CHECK=ON`. Other CUDA 10.2 archive
production fails unless `CMAKE_SYSTEM_PROCESSOR` is `aarch64` or `arm64`.

## 6. Test & Verification Strategy (Agent Obligations)

Repository-local `scripts/` are the canonical, container-compatible entry
points for formatting, boundary, preset, STM32, and static-analysis checks.

Every code change must be verified from the repository root using the
orthogonal presets in §5.1:

1. **Motion + firmware protocol:** `cmake --build --preset motion-desktop-debug && ctest --preset motion-desktop-debug --output-on-failure` for host tests (fixed-size SPI frames/CRC, next-transfer reply semantics, kinematics, ramps, faults, heartbeat timeout, shutdown). `cmake --build --preset motion-stm32-debug` must remain `-Werror`-clean and fit 128 KB Flash / 32 KB SRAM. Release builds are checked with `motion-stm32-release` and `motion-desktop-release`.
2. **Scanner + CUDA (three tiers):**
   * **Tier 1:** `cmake --build --preset scanner-desktop-debug && ctest --preset scanner-desktop-debug --output-on-failure` verifies `svx_cuda_core_cpuref`, mocks, scanner orchestration, `svx::api::client`, and `svx::api::simulation`.
   * **Tier 2:** `cmake --build --preset cuda-core-jetson-check` in the CUDA 10.2 / GCC 8 Docker toolchain verifies C++14, Maxwell `sm_53`, and the unchanged C ABI on an explicitly allowed x86_64 compile-only host. It installs nothing. CUDA 10.3–11.7 is rejected; production archives require an `aarch64`/`arm64` processor.
   * **Tier 3:** manual on-Jetson build/run using the aarch64 `cuda-core-jetson` production artifact and `cmake --build --preset scanner-jetson-debug`, followed by the 4 GB shared-RAM measurements. Scanner Jetson configuration requires a sourced Yocto SDK and `SVX_PREBUILT_CUDA_CORE_DIR` with `include/cuda_core_api.h` and `lib/libsvx_cuda_core.a`.
   * `cuda-core-desktop` is a manual CUDA 11.8–12.x / `53-virtual` GPU cross-check and never replaces Tier 2/3.
3. **Yocto:** for `yocto/meta-solvox/`, run recipe/DTS syntax checks and `bitbake` parse/config checks, including `bitbake -c kernel_configcheck linux-tegra`.
4. **Client:** `cmake --build --preset client-debug && ctest --preset client-debug --output-on-failure` covers the Qt-free core plus, when Qt ≥ 6.5 is available, the Qt layer. Run the `all_qmllint` target and `qmlformat -i` on modified QML; verify `client-release` separately.
5. **SIL:** `cmake --build --preset simulation-debug && ctest --preset simulation-debug --output-on-failure` covers the headless world. The `svx_simulation` end-to-end label launches independently built `motion-desktop` and `scanner-desktop`; GPU-free mode uses `svx_cuda_core_cpuref`. Standard PR CI remains GPU-/Qt-free unless a dedicated Qt job is selected.
6. **Decoupling and SIL grep gates** must all return nothing:
   ```bash
   grep -rEn '#include .*(cuda_core|librealsense2|spidev|gpiod|firmware/)' src/apps/client/ src/shared/api/client/
   grep -rEn '#include <Q' src/firmware/
   grep -rEn 'api/simulation|hal/desktop|osal/desktop' \
       src/firmware/motion/app src/firmware/motion/hal/concepts.hpp \
       src/firmware/motion/hal/stm32 src/firmware/motion/osal/concepts.hpp \
       src/firmware/motion/osal/stm32 src/firmware/scanner/platform/jetson src/apps/client/
   grep -rEn '#include .*(firmware/|apps/client/)' src/apps/simulation/ src/shared/api/simulation/
   ```
7. **Formatting and static analysis:** run `clang-format --dry-run --Werror` on modified C/C++/CUDA files and `clang-tidy` against the matching preset database. The custom plugin is built once by the dedicated `tools` preset and loaded from `build/tools/tools/clang-tidy/custom-style.so`; it is not rebuilt in every consumer preset. ARM lint uses `motion-stm32-debug` plus the ARM sysroot; desktop lint uses the corresponding `motion-desktop-*`, `scanner-desktop-*`, `client-*`, or `simulation-*` database. `.cu`/`.cuh` files use formatting plus Tier 2 `nvcc` only. Zero warnings (`WarningsAsErrors: "*"`) are required; suppressions must name checks and justify the exception. Every compile-capable preset emits `compile_commands.json` at `build/${presetName}`.
8. **Hardware / KiCad:** run `kicad-cli sch erc` and `kicad-cli pcb drc --schematic-parity` with `--severity-error --exit-code-violations`; persist `hardware/reports/erc.json` and `drc.json` with zero unwaived errors. Regenerate `hardware/exports/carrier_pcb.step` and `carrier_pcb_outline.dxf` whenever outline, mounting holes, tall components, or connectors change, and synchronize `hardware/contracts/pinout_contract.md`.
9. **Mechanical / CAD:** run Fusion 360 MCP full-range swept-motion interference and DfAM checks and persist `mechanical/reports/cad_verification.json`. Require zero collisions, ≤ 220 × 220 × 220 mm bodies, ≤ 45° structural overhangs, HDT ≥ 75 °C thermal/load materials, and stated PCB/thermal clearances. Regenerate `mechanical/exports/*.stl` and `kinematics_contract.json`; run `ctest --preset simulation-debug` and `ctest --preset scanner-desktop-debug` when exports change.

## 7. Project Phases & Milestones (Orchestrator Roadmap)

Milestones are ordered by dependency. Each contract comes before the code that uses it: M2 before M4/M7, M3 before M7/M8, and M5 before M6/M7. Up to Milestone 8, everything is verifiable without Solvox hardware; the only exception is M1, which uses the stock P3449 DevKit. A milestone closes only when **every** exit criterion is shown by a named CI job / `ctest` label or by a measurement recorded in the closing PR. Hardware results go in `docs/jetson_bringup.md` or `hardware/`. Numeric thresholds are initial values. Scope, deliverables and thresholds may be refined under §8; each such change is logged in §8.4 in the same PR.

* **Milestone 1 – Foundation & Tooling:**
  * *Deliverables:* `.devcontainer/` (Dockerfile + `devcontainer.json`) pinning the CI toolchains; the unified `src/` tree and top-level `yocto/`; root `CMakePresets.json` declaring the §5.1 orthogonal matrix via `SVX_TARGET`, `SVX_MOTION_PLATFORM`, `SVX_SCANNER_PLATFORM`, and `SVX_BUILD_TESTS`, with compile databases at `build/${presetName}`. The dedicated `tools` preset builds `custom-style.so` once. `.github/workflows/ci.yml` runs format, lint, motion/scanner/client tests, ARM size, and the updated decoupling/SIL gates. Qt probing remains confined to client presets. Jetson Nano P3449 DevKit standalone QSPI U-Boot → NVMe bootloader baseline.
  * *Exit criteria:* (1) every required preset configures/builds in the DevContainer and CI, and `clang-format`/`clang-tidy` versions match. (2) `ci.yml` is green on a PR into `develop`; deliberate format and `-Werror` violations fail once. (3) `motion-stm32-debug` links a minimal Cortex-M4F image with 128 KiB/32 KiB regions and a reported size. (4) `client-debug` with `SVX_BUILD_TESTS=ON` passes its headless API/core tests on a runner with no Qt SDK. (5) P3449 DevKit completes QSPI flash and ≥ 10 NVMe cold boots as recorded in `docs/jetson_bringup.md`.
* **Milestone 2 – Protocol Definition: STM32 ↔ Jetson (SPI):**
  * *Deliverables:* `docs/protocol_spec.md` covering:
    * fixed frame size/MTU and byte offsets of every field;
    * exact CRC-16-CCITT parameters (poly `0x1021`, init, reflection, xorout, check value);
    * sequence, `ACK` and `NACK` rules and error codes;
    * a next-transfer reply timing diagram including `DATA_READY` assert/deassert;
    * the `PROTOCOL_VERSION` handshake and what happens on a mismatch;
    * heartbeat period and STM32 host-loss timeout;
    * the full §4.1 message catalogue, including UI/OLED status and pairing prompt;
    * the clean-shutdown request/ack sequence.

    Plus header-only, zero-allocation `src/firmware/shared/protocol/` (`svx::firmware::protocol`, framing/CRC/codec headers) and host tests.
  * *Exit criteria:* `motion-desktop-debug` green with:
    * round-trip of every message type;
    * the CRC check-value test and exhaustive single-bit-flip detection;
    * a ≥ 10⁶-iteration random fuzz that never crashes and never accepts a CRC-mismatched frame;
    * rejection of corrupted, truncated, all-`0x00` and all-`0xFF` frames;
    * sequence rollover;
    * the next-transfer model (the reply to transfer *n* is clocked out on *n+1*);
    * version mismatch → `NACK`.

    Also: the headers compile in a `motion-stm32-debug` translation unit under the full §3 flag set (`-Werror`); the image contains no `malloc`/`_sbrk`/`operator new` symbols (`nm`); sizes/offsets are `static_assert`ed and match `protocol_spec.md`; zero `clang-tidy` warnings.
* **Milestone 3 – Protocol Definition: PC ↔ Jetson (TCP Contract):**
  * *Deliverables:* `docs/desktop_api_spec.md` (port 47800, 24-byte LE header, type IDs and per-type caps, CRC-32C, `Hello`/`HelloAck` major/minor + `authNonce`, `Nack` codes, pairing/challenge, lease, ping, bulk, mesh format). Header-only `src/shared/api/client/` (`svx::api::client`) plus tests.
  * *Exit criteria:* `client-debug` passes headless tests without a Qt SDK, and the same tests pass in `scanner-desktop-debug` (GCC 11+). The tests cover:
    * CRC-32C `"123456789"` → `0xE3069283`;
    * round-trip of every message;
    * byte-wise and split-stream `FrameReader` feeding;
    * bad magic/version/CRC and oversized frames rejected **before** any allocation (allocation-counting test);
    * major mismatch → `Nack(Incompatible)` and unknown minor type → `Nack(Unsupported)`;
    * mesh caps (≤ 2 M vertices / 4 M triangles) and index-range validation.

    Also: the decoupling grep gate is clean, and `static_assert`ed sizes match the spec tables.
* **Milestone 4 – STM32 Firmware & Hardware-Free SIL:**
  * *Deliverables:*
    * `src/firmware/motion/app/`: S-curve planner, stop-and-go state machine with `settle_ms`, homing, encoder/step tracking, protocol handler, heartbeat stop, shutdown, OLED, and Debug CLI.
    * `src/firmware/motion/osal/{concepts.hpp,stm32/,desktop/}`: static tasks/queues/timers plus desktop POSIX scheduler.
    * `src/firmware/motion/hal/{concepts.hpp,stm32/,desktop/}`: STM32 LL/DMA/timer/startup and desktop `VirtualNvic`, command-rate steppers, simulation sockets, PTY, OLED mirror, and IWDG behavior.
    * `src/shared/api/simulation/` v1.0 (SPI/DRDY/plant/control) + tests.
    * independently runnable `motion-desktop` plus `motion-desktop-*` presets.
  * *Exit criteria:* `motion-desktop-debug` green, including harness scenarios:
    * handshake and `HOME_ALL`;
    * `MOVE_TO` → `MOTION_READY` no earlier than `settle_ms` after motion ends, with reported angles equal to the targets;
    * heartbeat loss → controlled stop within the configured timeout + ≤ 1 tick;
    * `EMERGENCY_STOP`;
    * power button → shutdown request → ack;
    * SPI CRC/length fault → `NACK` + resync;
    * IWDG restart;
    * the PTY CLI answers `help`/`status`.

    Also:
    * `motion-stm32-debug` is `-Werror`-clean and fits in 128 KiB Flash / 32 KiB SRAM, with headroom and per-task stack high-water marks (from the SIL run) reported in the PR;
    * no heap symbols;
    * `build/motion-stm32-debug/compile_commands.json` contains no `hal/desktop`, `osal/desktop`, or simulation API sources;
    * `configCHECK_FOR_STACK_OVERFLOW` is enabled;
    * the SIL grep gate is clean.

    No physical hardware is required. A Nucleo-G431RB smoke test is optional and doesn't gate this milestone.
* **Milestone 5 – Protocol Definition: CUDA Core ↔ Scanner App (`svx_*` C-ABI):**
  * *Deliverables:* `src/firmware/scanner/cuda_core/include/cuda_core_api.h`, an `extern "C"` POD-only header, containing:
    * `svx_status_t`;
    * opaque `svx_tsdf_handle_t`;
    * the session config (voxel size, truncation, crop volume, pool cap with default 1.2 GiB and hard max 1.5 GiB);
    * `svx_depth_frame_t`, `svx_pose_se3_t`, `svx_mesh_view_t`, compare result/statistics;
    * the session lifecycle `create` → `integrate` → `extract_mesh` → `align_and_compare` → `destroy`;
    * an explicit `svx_*_destroy()`/`svx_*_free()` for every allocation;
    * ABI version macros + a runtime version query;
    * zero exceptions/STL across the boundary.

    Plus a mock backend, compile-check TUs for C11/C++14/C++20, scanner tests, and the `cuda-core-jetson-check` Tier 2 CUDA 10.2 Docker preset + CI job.
  * *Exit criteria:* the header compiles warning-free as `-std=c11 -pedantic` (GCC 11), C++14 (`nvcc` 10.2 + GCC 8 in Tier 2) and C++20 (GCC 11+). `static_assert`ed size/alignment of every POD struct is identical in all three modes. Mock contract tests in `scanner-desktop-debug` cover:
    * the full lifecycle;
    * an error status for every `NULL`/invalid handle;
    * a pool cap > 1.5 GiB rejected;
    * every returned buffer released only through its `svx_*_free()`/`destroy`, with no leaks under LeakSanitizer or Valgrind;
    * version query = header macros.

    Also: `cuda-core-jetson-check` is green in CI.
* **Milestone 6 – Jetson CUDA Core (`cuda_core`):**
  * *Deliverables:* the §3 Domain B pipeline in `.cu`: temporal averaging, bilateral filter, background/turntable cropping, projective point-to-plane GPU-ICP seeded with the scanner `SE(3)` pose, Voxel-Hashing TSDF with a tracked `cudaMalloc` pool (≤ 1.2–1.5 GB), Marching Cubes → welded indexed mesh + watertight base closure, coarse + ICP CAD-to-scan alignment, and per-vertex signed deviation + statistics. Plus `svx_cuda_core_cpuref` (C++14, same C-ABI), Tier 1 synthetic-scene tests, and `cuda-core-desktop`.
  * *Exit criteria:* `scanner-desktop-debug` green on synthetic depth (analytic sphere/cube/cylinder, seeded noise):
    * noise-free mesh-to-GT RMS ≤ 0.5 × voxel size;
    * output is a closed 2-manifold after base closure (every edge shared by exactly 2 triangles);
    * 0 points outside the crop volume are integrated;
    * ICP converges from ±3° / ±5 mm seed error to ≤ 0.1° / ≤ 0.1 mm;
    * CAD alignment recovers a known random `SE(3)` within 0.1 mm / 0.1°;
    * identical-mesh deviation |d| ≤ 0.01 mm, with NaN only where there is no correspondence;
    * the deviation array is index-aligned with `extract_mesh`;
    * pool exhaustion returns an error status and tracked bytes never exceed the cap.

    Also: Tier 2 `cuda-core-jetson-check` is green for all `.cu`/`.cuh`. A manual `cuda-core-desktop` run agrees with `cpu_ref` within documented tolerances; this is recorded in the PR and is supplementary only. Tier 3 is deferred to M9.
* **Milestone 7 – Simulation App & Scanner SIL:**
  * *Deliverables:*
    * `src/apps/simulation/`: native `svx_simulation` with a headless world (Embree D415, 2-axis plant, `gt.jsonl`) that launches independent `motion-desktop` and `scanner-desktop` binaries and connects optional `svx_client`.
    * `src/firmware/scanner/`: `ICamera`/`ISpiLink`/`ISystemControl`, `platform/{jetson,desktop}`, motion orchestration, calibration, export, and `link/`.
    * `simulation-debug` / `simulation-release` presets + CI labels for headless end-to-end tests.
  * *Exit criteria:* `simulation-debug` green for plant/camera determinism. `scanner-desktop-debug` green for mocks:
    * frames before `MOTION_READY` + 1 exposure interval are discarded;
    * calibration recovers synthetic GT extrinsics within ≤ 0.1 mm / 0.05°;
    * `LinkSession` auth, backpressure and cap tests pass.

    `ctest --preset simulation-debug -L sil-e2e` is green GPU-free and Qt-free, using a headless `svx::api::client` test client:
    * handshake/heartbeat;
    * a full 360° stop-and-go scan with 0 integrated frames inside a GT motion/exposure window;
    * exported watertight STL vs scene GT within the scenario tolerance;
    * compare against a known CAD;
    * E-stop, power-button shutdown, SPI fault injection, homing, STM32 watchdog restart.

    Also: `SVX_SCANNER_PLATFORM=jetson` compiles (compile-only) in the DevContainer against `libgpiod` v1 + `librealsense2` headers, and the SIL grep gate is clean.
* **Milestone 8 – Native Qt 6 Desktop Application & Full E2E SIL:**
  * *Deliverables:* `src/apps/client/`:
    * `core/`: session state machine, mesh assembler, normals, deviation stats, colormap LUT, endpoint policy incl. `--endpoint`/`SVX_DEVICE_ENDPOINT`;
    * `qt/` adapters;
    * QML scan/inspect/compare/export views;
    * `QQuick3DGeometry` + `CustomMaterial` heatmap.

    Plus `tools/mock_device/` and `client-debug`/`client-release`.
  * *Exit criteria:* `client-debug` headless tests are green without Qt; Qt tests run with `QT_QPA_PLATFORM=offscreen`, `all_qmllint` clean, and `qmlformat` idempotent. The client renders a ≥ 1 M-triangle heatmap from `mock_device`. A full `svx_simulation` E2E run launching `svx_client`, `scanner-desktop`, and `motion-desktop` shows:
    * the USB class `127.0.0.1` controls without pairing;
    * the LAN class `127.0.0.2` stays unpaired/`Observer` until pairing is confirmed through the simulation OLED mirror + button injection, and the stored token is reused after reconnect;
    * control-lease exclusivity across two clients;
    * scan → compare → mesh + deviation download with verified transfer CRC → STL/OBJ/PLY export saved;
    * killing the client mid-transfer releases the lease/snapshots without affecting the STM32 heartbeat.

    Also: the decoupling grep is clean.
* **Milestone 9 – Yocto BSP (`meta-solvox`) & Jetson DevKit Bring-up:**
  * *Deliverables:* `yocto/meta-solvox/` (Kirkstone + `meta-tegra` `kirkstone-l4t-r32.7.x`, Kernel 4.9) containing:
    * a DevKit machine config (P3448-0000 on P3449; the custom-carrier machine follows in M10);
    * DTS/pinmux for `SPI0`, `DATA_READY`, xudc device role + VBUS extcon, with PCIe root port 1 kept enabled;
    * U-Boot NVMe `boot_target` + pinned QSPI DTB or explicit `FDT`;
    * `linux-tegra_%.bbappend` + config fragment;
    * `solvox-usb-gadget` (ConfigFS RNDIS+ECM, `sxbr0`), `solvox-network-config`, `avahi`;
    * `librealsense2` (RSUSB), `libgpiod` v1, `libjpeg-turbo`, prebuilt `cuda_core` (GCC 8), scanner app (GCC 11+) + `systemd` unit;
    * an optional read-only rootfs + `/data`.

    Plus the Tier 3 test protocol and its results.
  * *Exit criteria:*
    * `bitbake -p` and `bitbake -c kernel_configcheck linux-tegra` are clean;
    * the image is flashed via `USB0` Force Recovery and boots from NVMe for ≥ 10 cold boots;
    * the USB0 gadget enumerates driverless on Windows 11/macOS/Linux, with `sxbr0` = `192.168.55.1` leasing `.100–.107` and no route/DNS, and `FORCE_RECOVERY*` still flashes afterwards;
    * on GbE, DHCP/IPv4LL works and `solvox.local`/`_solvox._tcp` is discovered by the desktop client;
    * the D415 enumerates at SuperSpeed and streams via RSUSB with Disparity Shift applied;
    * `spidev0.0` transfers and `DATA_READY` edges are seen via `libgpiod` v1 (header loopback, or a Nucleo-G431RB running M4 firmware at reduced SCLK);
    * Tier 3: on-device `cuda_core` matches `cpu_ref` on recorded frames within tolerance;
    * a 30-minute scan + compare + download loop with an active desktop client causes no OOM, keeps the TSDF pool ≤ its cap, never lets `MemAvailable` drop below 256 MiB, and has no thermal throttling (`tegrastats` log attached).
* **Milestone 10 – Custom Carrier PCB & Electrical Bring-up:** (*Primary:* **Hardware Pillar**; *Supporting:* **Software Pillar** for the custom Yocto carrier machine/pinmux/DTS.)
  * *Deliverables:* `hardware/` KiCad 4-layer carrier: schematic, stackup with the fab impedance report, layout, BOM, Gerbers, power-sequencing notes. It covers:
    * Jetson SO-DIMM;
    * STM32G431 with `NRST`/`BOOT0` from the Jetson;
    * 2× TMC2209;
    * USB0 Type-C PC Link (Rd, VBUS sense-only with `Ioff` isolation, HS ESD) + `FORCE_RECOVERY*`;
    * RJ45 GbE MagJack (Bob Smith, LEDs, 100 Ω MDI);
    * M.2 Key-M on direct `PCIE0` x4;
    * USB 3.0 for the D415;
    * the Debug USB-C console with dual CP2105 + TXU0202;
    * `TXU0304` + 1-channel unidirectional SPI/`DATA_READY` shifter;
    * the 12 V power tree;
    * a dedicated hardware power sequencer + always-on STM32 power button;
    * a hardware E-stop on TMC2209 `EN`.

    Plus fabricated boards, the custom carrier machine/bootloader pinmux/DTS in `meta-solvox`, an electrical bring-up report, versioned `hardware/contracts/pinout_contract.md` v1.0, and `hardware/exports/carrier_pcb.step` plus `carrier_pcb_outline.dxf` at `PCB_MECH_CONTRACT_VERSION` v1.0 locking board/port datums, M3 holes, and height/thermal keep-outs for M11.
  * *Exit criteria:*
    * KiCad ERC/DRC clean, with any waivers documented;
    * automated `kicad-cli` ERC/DRC JSON reports contain zero unwaived errors, including schematic parity;
    * the exported `carrier_pcb.step` contains complete Jetson/heatsink, M.2 NVMe, MagJack, USB-C, USB 3.0, 12 V, and header envelopes;
    * the *Jetson Nano Product Design Guide* checklist is reviewed before fab;
    * scope-measured `POWER_EN`/`SYS_RESET*`/`CARRIER_PWR_ON`/`MOD_SLEEP*` sequencing meets the PDG;
    * no back-powering with the module off and Debug/PC-link hosts attached;
    * the E-stop drops `EN` with the STM32 held in reset;
    * NVMe Gen2 x4 with 0 corrected/uncorrected AER errors over ≥ 300 s / ≥ 3.75 GiB read (Turing Pi 2 baseline);
    * RCM flashing via `FC_REC` and the USB0 gadget both work;
    * GbE links at 1000 Mb/s and its LEDs work;
    * the D415 runs at SuperSpeed;
    * `SPI0`/`DATA_READY` signal integrity is clean at the target SCLK;
    * the STM32 is flashed from the Jetson via the ROM bootloader;
    * both Debug UART channels log at the same time across power cycles;
    * ≥ 10 cold boots with the carrier machine image.
* **Milestone 11 – 3D-Printed Mechanical Construction & Rig Assembly:** (*Primary:* **Construction Pillar**; *Supporting:* **Software Pillar** for SIL/scanner kinematic and STL integration.)
  * *Deliverables:*
    * Parametric Fusion 360 assemblies under `mechanical/cad/`, modeled against `docs/goal.jpeg` and the M10 carrier STEP: actively/passively cooled base with port cutouts; angled OLED/dial/button/power/E-stop bezel; bearing Ø 200 mm turntable with Axis 1 encoder; curved truss Axis 2 arm with ≥ 5:1 reduction, hard stops and homing; rigid D415 plus diffuse LED ring with Precision and indexed Extended mounts; and separated cable/service-loop routing.
    * `mechanical/exports/mechanical_bom.csv`, per-part slicer/print specification (PETG/ASA/PC-CF, walls/infill/orientation), fit-gauge results, and the printed/heat-set assembled rig.
    * `mechanical/contracts/kinematics_contract.json` v1.0 and watertight enclosure/front-panel/turntable/tilt-arm/sensor-head STL plus `solvox_rig.step`, integrated as simulation scene geometry and scanner nominal extrinsic priors.
  * *Exit criteria:*
    * `mechanical/reports/cad_verification.json` records zero collisions over 0°–360° turntable motion and the full tilt range at both camera positions, including carrier STEP, heatsink, motors, and USB 3.0 connector envelope.
    * Every DfAM gate passes: body bounds ≤ 220 × 220 × 220 mm, structural overhangs ≤ 45°, XY-perimeter load orientation on arm/clevis/cradle, HDT ≥ 75 °C thermal/structural material, ≥ 5 mm Jetson-heatsink and ≥ 3 mm under-PCB clearance.
    * Fit-gauge prints validate M3/M4 heat-set bosses, bearing press seats, and shaft couplers before full printing.
    * `mechanical/docs/bringup_fit_report.md` records stress-free PCB fit; clean USB0, `FC_REC`, RJ45, Debug USB-C, and 12 V engagement; clean UI/E-stop fit; unobstructed D415 FOV; and ≥ 30 mm USB 3.0 bend radius with zero tug through 100 full-tilt cycles.
    * Dial/fiducial measurements show platter axial/radial runout ≤ 0.15 mm and post-`settle_ms` tilt repeatability ≤ 0.05°.
    * `ctest --preset simulation-debug` and `ctest --preset scanner-desktop-debug` pass tests loading the versioned kinematic contract and STL exports.
* **Milestone 12 – Complete System Integration, Calibration & Release `v1.0.0`:** (*Joint:* **Software + Hardware + Construction Pillars**, coordinated by the human PM.)
  * *Deliverables:* integration of the M10 carrier and M9/M10 Yocto image in the M11 station; production harness integration of STM32 ↔ Jetson SPI, motors/encoders/UI/E-stop; hand-eye/camera-to-turntable calibration recording the calibrated `SE(3)` delta from M11 nominal; closed-enclosure thermal soak; E-stop/fault matrix; SIL ↔ Tier 3 and real D415 noise correlation; packaged desktop client (`windeployqt`/`macdeployqt`/AppImage) plus Qt Quick 3D licensing decision; and release v1.0.0.
  * *Exit criteria:*
    * extrinsic calibration residual and calibrated-versus-nominal CAD `SE(3)` offsets are recorded;
    * reference-artifact accuracy is met (**v1 Precision Mode:** objects ≤ 20 cm at 0.3–0.5 mm; **Extended Mode:** up to ~45 cm at ~1.0 mm);
    * a physical scan → watertight export → CAD deviation compare works from the desktop client over both USB0 and GbE;
    * a closed-enclosure 30-minute scan + compare + download soak has zero thermal throttling, temperatures within spec, zero heat-induced print creep, and `MemAvailable ≥ 256 MiB`;
    * every row of the fault matrix passes: E-stop mid-move (hardware `EN` cut), limit switch, heartbeat loss, SPI fault, client disconnect, and power button mid-scan → clean shutdown with no NVMe filesystem errors;
    * SIL scenarios reproduce on hardware within documented tolerances;
    * Tier 3 RAM stays within the 4 GB budget and the sparse TSDF cap with an active client during compare + download;
    * PC-link throughput, discovery, pairing and reconnect are measured;
    * the packages install and connect on Windows 11/macOS/Linux;
    * the licensing decision is logged in §8.4;
    * the release is cut via `release/v1.0.0`.

## 8. Living Architecture & Iterative Refinement Policy

### 8.1 Principle
The Solvox architecture is **iterative, not frozen**. Architectural adjustments during any milestone are expected and encouraged whenever implementation, SIL testing, or hardware bring-up reveals a cleaner or more practical solution. This document stays the single source of truth by describing the system *as built*.

### 8.2 Freedom Inside the Active Module
During a milestone, agents may freely change the internal architecture of the module currently being implemented: classes, threading models, state machines, data structures, internal helpers, and module-local interfaces/concepts. This document is not a blocker for such changes, as long as these invariants hold:
* **Safety:** hardware E-stop on TMC2209 `EN`; STM32 watchdog + heartbeat host-loss stop; limit switches; clean shutdown protecting NVMe; the desktop client is never a safety channel.
* **Real-time:** hardware timer PWM/DMA `STEP` bursts; ISR rules (`*FromISR()`, `configMAX_SYSCALL_INTERRUPT_PRIORITY`, `volatile` only for MMIO); `desktop_link` never blocks SPI/heartbeat threads; `hal/desktop` + `osal/desktop` ISR emulation via `VirtualNvic` + tick hook.
* **Memory:** STM32 zero heap within 128 KB Flash / 32 KB SRAM; Jetson 4 GB system-wide budget with sparse TSDF pool cap ≤ 1.2–1.5 GB, identical in Jetson CUDA, CPU reference, and desktop CUDA SIL; `desktop_link` ≤ 32 MB bounded buffers.
* **Hardware & Mechanical DfAM:** Jetson PDG sequencing and zero-back-powering; `TXU0304` plus one unidirectional SPI/DATA_READY shifter; zero unwaived KiCad ERC/DRC errors; every FDM body ≤ 220³ mm, structural overhangs ≤ 45°, and HDT ≥ 75 °C with required thermal separation; zero-collision Fusion 360 full-motion sweep; synchronized pinout, carrier STEP, kinematic, and STL contracts.
* **Boundaries & toolchains:** CUDA 10.2 / GCC 8 / C++14 / `sm_53`; `src/firmware/motion/app/` free of HAL/RTOS/POSIX/simulation includes; link-time HAL and OSAL seams select exactly one `{stm32,desktop}` backend; scanner is Qt-free; all §6 decoupling/SIL grep and preset gates; SIL never shipped; upstream Yocto layers untouched.

If an internal change makes a description in §3–§6 inaccurate, update that description in the same PR, or at the latest in the PR that closes the milestone. Changing an invariant itself is a system-level decision under §8.3. Safety invariants are never relaxed.

### 8.3 Controlled Evolution of Cross-Module and Cross-Pillar Contracts
`src/firmware/shared/protocol/` (+ `docs/protocol_spec.md`), `src/shared/api/client/` (+ `docs/desktop_api_spec.md`), `src/shared/api/simulation/`, the `svx_*` C-ABI (`cuda_core_api.h`), `hardware/contracts/pinout_contract.md`, `hardware/exports/carrier_pcb.step`, `mechanical/contracts/kinematics_contract.json` (+ STL/STEP exports), and system-level decisions (toolchains, presets, budgets, topology, §7 roadmap) may be revised in any later milestone when needed. Each such change:
1. updates `docs/PROJECT_SPEC.md`, plus `docs/protocol_spec.md` / `docs/desktop_api_spec.md` where applicable, **in the same PR**;
2. bumps the matching version: `PROTOCOL_VERSION`; `API_VERSION_MAJOR.MINOR` (additive → minor, breaking → major); the `svx::api::simulation` version; the `svx` ABI version; `PCB_PINOUT_CONTRACT_VERSION`; `PCB_MECH_CONTRACT_VERSION`; or `CAD_KINEMATICS_CONTRACT_VERSION`, coupling PCB identifiers to machine/DTS and PCB revisions;
3. updates producers, consumers and tests in the same PR, or as a contract-first PR that is merged before consumer PRs;
4. is designed by the owning pillar's Architect (Software Architect, PCB Architect, or CAD Architect), scheduled as a single-writer contract-first task by the corresponding Lead (Software Lead, Hardware Lead, or Construction Lead—coordinated across pillars by the human PM when cross-discipline contracts change), and blocked by the corresponding Reviewer (Software Reviewer, PCB Reviewer, or CAD Reviewer) if steps 1–3 are missing;
5. gets an entry in §8.4.

### 8.4 Architecture Change Log
| Date | Milestone | Change | Rationale | Affected contracts / docs |
| :--- | :--- | :--- | :--- | :--- |
| 2026-12-09 | — | Roadmap restructured into 11 milestones; living-architecture policy (§8) added | Contract-first sequencing, hardware-free SIL before BSP/PCB, objective exit criteria | `PROJECT_SPEC.md` §7–§8, `jetson_bringup.md`, `.github/copilot-instructions.md`, `.github/agents/*` |
| 2026-12-10 | M1 | Unified all first-party modules under `src/`, moved `meta-solvox` to top-level `yocto/`, and replaced aggregate presets with the orthogonal target/platform/test matrix | Makes independently built motion, scanner, client, CUDA, and simulation artifacts explicit; centralizes contracts and tooling | `PROJECT_SPEC.md` §3, §5–§8; `milestone_1_plan.md`; `CMakePresets.json` (implementation follows) |
| 2026-12-10 | M1 | Split aarch64 `cuda-core-jetson` production installs from the non-installing x86_64 `cuda-core-jetson-check` Tier 2 gate; hardened prebuilt imports, Yocto SDK compilers, and the STM32 zero-heap `nm` gate | Prevents host archive installation and accidental x86_64 production artifacts while preserving a distinct M1 CPU-stub placeholder until M5/M6 adds `.cu` code | `CMakeLists.txt`; `CMakePresets.json`; scanner/motion CMake; Jetson toolchain; `PROJECT_SPEC.md` §5.1, §6, §8.4 |
| 2026-12-10 | M2 | Formalized `svx::firmware::protocol` v1.0: authoritative `docs/protocol_spec.md`, fixed 64-byte CS-framed SPI DMA MTU, CRC-16/CCITT-FALSE, next-transfer replies, deterministic `ACK`/`NACK`, 20-message catalogue, heartbeat/host-loss and shutdown timing | Locks the zero-heap STM32 ↔ Jetson contract before M4/M7, including collision-safe async `DATA_READY` delivery and loss/duplicate handling | `docs/protocol_spec.md`; `docs/milestone_2_plan.md`; `docs/PROJECT_SPEC.md` §4.1, §7, §8.4; `src/firmware/shared/protocol/*` |
| 2026-12-11 | — | Replaced single-pillar 5-agent setup with 3-pillar 13-agent flat organization (Software, Hardware/KiCad CLI, Construction/Fusion 360 MCP); added §2.3 3D-printed CAD & DfAM architecture, §4.5 cross-discipline `hardware/` ↔ `mechanical/` ↔ `src/` contracts, and expanded §7 from 11 to 12 milestones (splitting M11 3D-printed construction from M12 full system integration) | Gives software, custom carrier PCB, and 3D-printed mechanical construction dedicated, tool-scoped specialist pipelines with explicit STEP/STL/kinematic/pinout contracts and objective fit/DfAM exit criteria | `.github/agents/*.agent.md`; `.github/copilot-instructions.md`; `docs/PROJECT_SPEC.md` §2.3, §4.5, §5–§8 |
| 2026-12-11 | — | Introduced `solvox-github-tracking` for execution-state-only Milestones/Issues, the 6-label taxonomy, active-milestone JIT issues, and the cross-pillar handoff protocol | Keeps GitHub tracking concise and execution-focused while preserving `PROJECT_SPEC.md` as the architecture source of truth and making contract ownership/read-only Lead execution explicit | `.github/skills/solvox-github-tracking/SKILL.md`; `.github/skills/solvox-gitflow/SKILL.md`; `.github/agents/*-lead.agent.md`; `.github/copilot-instructions.md`; `docs/PROJECT_SPEC.md` §5, §8.4 |
| 2026-12-11 | M3 | Formalized `svx::api::client` v1.0 as the 24-byte little-endian PC ↔ Jetson TCP contract on port 47800 | Locks CRC-32C framing, pre-allocation caps, session trust/pairing/HMAC, versioned `Nack`, exclusive control, bounded bulk streaming, and indexed mesh/deviation transfer before endpoint implementation | `docs/desktop_api_spec.md`; `docs/milestone_3_plan.md`; `docs/PROJECT_SPEC.md` §4.2–§4.3, §7, §8.4; `src/shared/api/client/` |
