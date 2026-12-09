# Project Specification: Autonomous 3D Scanning & CAD Inspection Station (Project "Solvox")

## 1. Project Goal & Value Proposition

Development of a standalone desktop 3D scanning and reverse-engineering station based on existing hardware (NVIDIA Jetson Nano module + Intel RealSense D415) and a custom-designed 4-layer carrier PCB with an integrated real-time motion controller (STM32G431).

### Core Use Cases

1. **Reverse Engineering:** Automated 360° multi-angle scanning with export as a watertight, dimensionally accurate 3D mesh (STL/OBJ/PLY), including base closure:
   * **v1 Precision Mode:** Objects **≤ 20 cm** at **0.3–0.5 mm** target accuracy (20–25 cm working distance with D415 Disparity Shift, temporal averaging, and TSDF fusion).
   * **Extended Mode (optional):** 2-position manual camera mount for larger objects (up to ~45 cm) at **~1.0 mm** accuracy.
2. **CAD-to-Scan Quality Control:** Loading a reference CAD model (STL), scanning a physical part (e.g., a 3D print), performing CAD-to-scan alignment (coarse alignment + ICP refinement), and computing a 3D deviation heatmap (nominal vs. actual comparison in mm).

### Operator Interaction

Beyond the on-device OLED + rotary encoder UI, all operator interaction (scan control, live status/preview, interactive 3D mesh inspection, reference CAD STL upload, deviation heatmap visualization, STL/OBJ/PLY export) runs in the **Solvox Desktop Client**—a native C++20 **Qt 6 Quick (QML) + Qt Quick 3D** application on the operator PC (Windows/macOS/Linux). It connects either via the Jetson `USB0` USB-C **"PC Link"** (USB Ethernet gadget, device `192.168.55.1`) or via optional **RJ45 Gigabit Ethernet** (`solvox.local`), using the identical `desktop_api` TCP protocol (§4.3) on both links. There is no on-device web server or Web UI.

### Desired End-Result Visual

![Solvox desired end-result visual](goal.jpeg)

## 2. System Architecture & Hardware Baseline

### 2.1 System Topology

```text
      Operator PC: Solvox Desktop Client (Qt 6 Quick / Quick 3D, C++20) -- desktop_api, TCP 47800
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

## 3. Software Domains & Architectural Boundaries

The project consists of **2 target firmware projects** (`firmware/stm32/`, `firmware/jetson/`) and **1 native desktop application** (`apps/desktop_client/`), organized into **5 software domains**, plus **2 shared interface contracts**: `firmware/shared/protocol/` (Jetson ↔ STM32 SPI) and `shared/desktop_api/` (PC ↔ Jetson TCP). Agents may only cross domain boundaries through the defined interface contracts.

### Domain A: STM32G431 Firmware (`firmware/stm32/`)

* **OS:** **FreeRTOS** + C++20 (static task allocation only: `configSUPPORT_STATIC_ALLOCATION = 1`, `configSUPPORT_DYNAMIC_ALLOCATION = 0`) + STM32 hardware timer PWM/DMA bursts for low-jitter `STEP` pulse generation (not one CPU interrupt per step) and SPI Slave DMA.
* **Hard Embedded Rules:**
  * **Hardware Budget:** **128 KB Flash, 32 KB SRAM** (`STM32G431CBT6`/`CBU6`), including per-task static FreeRTOS stacks.
  * **Compiler Flags:** `-std=c++20 -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -fno-exceptions -fno-rtti -Wall -Wextra -Wconversion -Wdouble-promotion -Werror`.
  * **No Dynamic Memory Allocation (Unconditional):** Zero heap allocation anywhere in `firmware/stm32/` or `firmware/shared/protocol/` (no `new`, `malloc`, `pvPortMalloc`, `std::vector`, `std::string`, `std::function`, etc., even during initialization). Use static FreeRTOS primitives (`xTaskCreateStatic`, `xQueueCreateStatic`), `etl::` (Embedded Template Library), or fixed-size static buffers.
  * **ISR Safety & Concurrency:** No blocking calls, no I/O, and no non-`FromISR` FreeRTOS calls in ISRs. Respect `configMAX_SYSCALL_INTERRUPT_PRIORITY` when calling `*FromISR()` APIs; use `std::atomic` / lock-free SPSC ring buffers or FreeRTOS task notifications/queues for ISR ↔ task synchronization; reserve `volatile` strictly for MMIO hardware registers.
  * **Safety:** Physical E-stop cuts TMC2209 `EN` directly in hardware (SPI `EMERGENCY_STOP` is secondary software protection); hardware watchdog + periodic heartbeat/keepalive timeout (host loss -> immediate controlled motor stop), limit switch monitoring, and `configCHECK_FOR_STACK_OVERFLOW` enabled.
* **Dual-Target Architecture & Platform Split:** Strict separation into `firmware/stm32/src/app/` (platform- and RTOS-independent C++20 logic: motion planner, S-curve profile, protocol parser, state machine; owns port value types and zero-overhead C++20 port concepts such as `IStepperDriver`), `firmware/stm32/src/osal/` (FreeRTOS OS abstraction layer: static tasks including the low-priority Debug CLI task, queues, timers, synchronization; common `config/FreeRTOSConfig.h` + per-port overlays `port/cm4/` (`GCC_ARM_CM4F`) and `port/posix/` (`GCC_POSIX`, `configUSE_TICK_HOOK 1`); `FREERTOS_HEAP` points to an empty `port/no_heap.c` so any `pvPortMalloc` reference fails to link), `firmware/stm32/src/hal/` (platform-neutral HAL **contract headers only**: free-function declarations + `hal::isr::*` callbacks implemented by `osal/`; no vendor, FreeRTOS, or POSIX headers), `firmware/stm32/src/hal_stm32/` (STM32G4 register/LL drivers, SPI Slave DMA, debug UART static DMA ring buffer, timer PWM/DMA steppers, ISRs & startup), and `firmware/stm32/src/hal_sim/` (Linux POSIX HAL for the SIL only, see "SIL Simulation Tooling"). CMake `SVX_STM32_PLATFORM=stm32|sim` links exactly one HAL implementation (link-time seam; no virtual dispatch, no `#ifdef` in `app/`/`hal/`/`osal/` sources except the per-port headers); `stm32-debug` never compiles `hal_sim/` or `shared/sim_api/` and its Flash/SRAM footprint is unaffected by the SIL.
* **Features:**
  * S-curve motion profiles for 2 axes with hardware timer PWM/DMA burst `STEP` generation.
  * Deterministic stop-and-go sequence including configurable settling time (`settle_ms`).
  * Homing sequence, turntable magnetic/quadrature encoder readout (tilt axis tracked via homing + step counting unless a second encoder is fitted), LED brightness control, local status UI (OLED + rotary encoder/buttons), and always-on power-button / clean-shutdown coordination with the Jetson.
  * Lightweight Debug CLI over the dedicated debug UART using a static DMA ring buffer in `src/hal_stm32/` (PTY-backed in `src/hal_sim/`) and a low-priority static FreeRTOS task in `src/osal/` (zero heap allocation, never blocking motion timers or SPI Slave DMA).

### Domain B: Jetson CUDA Compute Library (`firmware/jetson/cuda_core/`)

* **Toolchain & Target Architecture (CRITICAL):** Because the Jetson Nano is locked to **CUDA 10.2** (L4T R32.7.x) on a **Maxwell** GPU, `nvcc` supports at most **GCC 8 / C++14** and must target **`sm_53`** (`-gencode arch=compute_53,code=sm_53`). Do not use Volta+ warp primitives or C++17/20 constructs.
* **Decoupling & Ownership:** `cuda_core` is built in isolation using `nvcc` + GCC 8 as a static/shared library and exposes exclusively a **session-level `extern "C"` C-ABI** (`create` → `integrate` → `extract_mesh` → `align_and_compare` → `destroy`) in `cuda_core_api.h`, keeping depth filtering and ICP internal. `scanner_app` owns camera-to-turntable calibration and converts encoder angles into the initial `SE(3)` pose; `cuda_core` refines pose via GPU-ICP and owns CAD-to-scan alignment.
* **System-Wide 4 GB Shared RAM Budget (CRITICAL):** The Jetson Nano shares **4 GB unified RAM** across CPU and GPU—and `cudaMalloc` consumes **non-swappable physical RAM**. Budget the entire system (Linux OS, `librealsense2` buffers, TSDF `cudaMalloc` pool, Marching Cubes output, CAD search structure, and the `desktop_link` TCP server with its bounded socket/bulk buffers) within 4 GB. Do NOT allocate a dense 3D voxel array!
  * Mandatory: **Voxel Hashing (Sparse TSDF)** with a fixed, configurable `cudaMalloc` pool cap (e.g., **≤ 1.2–1.5 GB**) backed by explicit pool tracking (avoid uncontrolled `cudaMallocManaged` thrashing).
* **Desktop GPU SIL Build (supplementary — never replaces Tier 2/Tier 3):** The `jetson-cuda-sim` preset compiles the unchanged `.cu` sources with a desktop CUDA toolkit 11.8–12.x (CUDA ≥ 13 is rejected because it drops Maxwell) using `CMAKE_CUDA_ARCHITECTURES=53-virtual` (PTX `compute_53` only, JIT on the desktop GPU, `__CUDA_ARCH__ == 530`), `CUDA_STANDARD 14`, `CUDA_EXTENSIONS OFF`. Rules: no desktop-only `#ifdef` paths in `.cu` files, no CUDA runtime APIs newer than 10.2, no reliance on unified-memory pointer aliasing (explicit copies), identical TSDF pool cap (default 1.2 GiB, hard max 1.5 GiB). The Tier 1 CPU reference is packaged as `svx_cuda_core_cpuref` implementing the identical `cuda_core_api.h` C-ABI (`SVX_CUDA_BACKEND=cpu_ref|cuda`) so the SIL also runs GPU-free.
* **CUDA Pipeline Stages:**
  1. Temporal averaging of $N$ depth frames (e.g., $N = 15$) for stationary noise reduction.
  2. Edge-preserving bilateral filter on the averaged depth image.
  3. **Background / turntable volume cropping** prior to TSDF integration (prevents stationary background smearing into ghost geometry).
  4. Point cloud projection + **GPU-ICP (Iterative Closest Point)**, pre-initialized with the `SE(3)` pose provided by `scanner_app`.
  5. TSDF volume integration (Voxel Hashing).
  6. GPU Marching Cubes mesh extraction + **watertight base closure** (hole closing or dual-pose flip-and-merge for the occluded bottom face).
  7. **CAD-to-scan alignment** (coarse alignment + ICP refinement, owned by `cuda_core`) prior to point-cloud/mesh-to-reference-CAD deviation heatmap calculation. `align_and_compare` yields a per-vertex float32 signed deviation (mm; NaN = no correspondence) indexed identically to the welded, indexed mesh returned by `extract_mesh`, plus summary statistics (RMS, mean, max, P95, inlier fraction) and the CAD→scan `SE(3)` transform.

### Domain C: Jetson Scanner Application (`firmware/jetson/scanner_app/`)

* **Toolchain:** Modern **C++20 (GCC 11+)**, linking against `cuda_core` and `librealsense2`.
* **Features:**
  * `librealsense2` wrapper (built with `-DFORCE_RSUSB_BACKEND=ON`, including Advanced Mode configuration for *Disparity Shift*).
  * SPI Master controller (`/dev/spidev0.0` + **`libgpiod` v1 API** edge monitor on `DATA_READY` IRQ—L4T Kernel 4.9 does not support `libgpiod` v2, which requires Linux ≥ 5.10) communicating with the STM32G431.
  * **Platform backends (compile-time `SVX_SCANNER_PLATFORM=jetson|sim`):** orchestration depends only on `ICamera` (`RealSenseCamera` | `SimCamera`), `ISpiLink` (`SpidevLink` = `/dev/spidev0.0` + `libgpiod` v1 | `SimSpiLink` = `shared/sim_api` Unix sockets; `transfer()` returns the slave's reply to the *previous* transfer, `dataReadyFd()` mirrors `gpiod_line_event_get_fd()`), and `ISystemControl` (`NRST`/`BOOT0`, power-off) implemented under `src/platform/{jetson,sim}/` and wired by `makePlatform()`. `IMotionController` is built on `ISpiLink` and identical on both. Jetson/Yocto builds never compile `src/platform/sim/` or `shared/sim_api/`.
  * Camera-to-turntable extrinsic calibration ownership: converts turntable/tilt encoder/step angles into the initial `SE(3)` pose handed to `cuda_core`.
  * Master scan state machine (orchestrating STM32 motion -> wait for `DATA_READY` + `MOTION_READY` -> discard frames arriving before `MOTION_READY` + 1 exposure interval -> frame capture -> handoff to `cuda_core`), periodic heartbeat/keepalive, UI button event handling, scan progress/status updates to the STM32 OLED, clean-shutdown request/ack handling, and STM32 ROM bootloader trigger (`NRST`/`BOOT0`) for field firmware updates.
  * Export pipeline (watertight STL, OBJ, PLY; PLY optionally carries per-vertex deviation) writing to the NVMe data partition (`/data/exports`, bounded retention).
  * **`desktop_link` server** (`scanner_app/src/link/`): non-blocking POSIX TCP + `epoll` on port `47800` implementing `shared/desktop_api/` (§4.3) over the `USB0` gadget and GbE—status telemetry (≤ 10 Hz), JPEG preview thumbnails (`libjpeg-turbo`, ≤ 5 fps), scan control under an exclusive control lease, chunked CAD STL upload streamed to `/data/cad`, and chunked mesh/deviation/export downloads streamed from `svx_mesh_view_t`-backed snapshots or files (no full in-memory copies). LAN clients require physical-presence pairing (OLED prompt + button confirm via the STM32); USB clients are implicitly trusted. The trust class is derived from the accepted socket's local address via `--trust-cidr <cidr>=usb|lan` (Jetson: `192.168.55.0/24=usb`, everything else LAN) and endpoints via `--listen <addr:port>`, so the SIL exercises the production classifier on loopback (`127.0.0.1` = USB class, `127.0.0.2` = LAN class). Runs in a dedicated I/O thread that never blocks the SPI/heartbeat or orchestration threads (bounded command queue + latest-value status/preview mailboxes). The desktop client is never a safety channel: client loss only releases the control lease; the STM32 heartbeat stays owned by `scanner_app`. No Qt and no HTTP/Web server in `scanner_app`.
  * Runs headless as a `systemd` service.

### Domain D: Jetson Yocto Embedded Linux BSP (`firmware/jetson/yocto/`)

* **Baseline:** Yocto **Kirkstone (4.0 LTS)** + `OE4T/meta-tegra` (`kirkstone-l4t-r32.7.x`), L4T Kernel 4.9, `meta-tegra-contrib` (`gcc8` for `nvcc`).
* **Custom Layer (`meta-solvox`):**
  * **Layer Hygiene:** Never modify upstream layers (`poky`, `meta-tegra`, etc.) directly; all customizations must live in `firmware/jetson/yocto/meta-solvox/` via `.bbappend` files and custom recipes.
  * **Custom Machine & Bootloader Pinmux:** Running `P3448-0000` on a custom carrier requires a **custom Yocto machine definition + bootloader pinmux configuration** (for `SPI0`, `DATA_READY` GPIO, `PCIE0`, USB0 VBUS-detect GPIO; `USB_VBUS_EN0` unused), not just a `.dts` edit.
  * Custom **Device Tree (`.dts`)**: Enables `PCIE0` x4 for M.2 Key-M NVMe, enables `SPI0` (`spidev0.0`) + `DATA_READY` GPIO for STM32 communication, disables unused DevKit peripherals (DisplayPort, CSI, USB hub), configures USB 3.0 & USB 2.0 ports. Enables `xudc@700d0000` with `xusb_padctl` port `usb2-0` in device role (`peripheral`, or `otg` with extcon ID pinned to device; VBUS-detect `extcon-gpio` cable; no `vbus-supply`) and keeps PCIe root port 1 (`pci@2,0`, x1, on-module RTL8111 GbE) enabled alongside `pci@1,0` x4.
  * U-Boot configuration with `nvme` as primary `boot_target` (distro-boot via `extlinux.conf`, with custom DTB flashed to QSPI or explicitly referenced via `FDT`).
  * **PC Link networking:** kernel config fragment via `linux-tegra_%.bbappend` (`CONFIG_USB_GADGET`, `CONFIG_USB_CONFIGFS`, `CONFIG_USB_CONFIGFS_RNDIS`, `CONFIG_USB_CONFIGFS_ECM`, `CONFIG_USB_CONFIGFS_NCM`, `CONFIG_USB_TEGRA_XUDC`, `CONFIG_BRIDGE`, RTL8111 driver `CONFIG_R8168`/`CONFIG_R8169`; verify symbols against the L4T 4.9 tree); `solvox-usb-gadget` recipe (ConfigFS script + `systemd` oneshot unit: RNDIS with MS OS descriptors + CDC-ECM, self-powered, serial-derived MACs); `solvox-network-config` recipe (`systemd-networkd` bridge `sxbr0` = `192.168.55.1/24` with built-in `DHCPServer`, `EmitRouter=no`, `EmitDNS=no`; GbE `.link` pinning `eth0` + `DHCP=ipv4` + IPv4 link-local fallback; `systemd-resolved` `MulticastDNS=no`); `avahi-daemon` (`allow-interfaces=sxbr0,eth0`, `_solvox._tcp` service on 47800). No NetworkManager/connman, no web server.
  * Recipes for `librealsense2` (RSUSB), `libgpiod` v1, `libjpeg-turbo`, `avahi`, `cuda_core`, `scanner_app`, and optional read-only rootfs with a separate data partition for scans.

### Domain E: Native Desktop Client (`apps/desktop_client/`)

* **Toolchain:** C++20 (GCC ≥ 11 / Clang ≥ 15 / MSVC 2022 / AppleClang ≥ 15), **Qt ≥ 6.5 LTS (6.8 LTS recommended)**: Qt Quick (QML), Qt Quick 3D, Qt Quick Controls 2, Qt Network. Licensing: Qt Quick 3D is GPLv3/commercial—the distribution model must be decided before release (LGPL fallback renderer: `QQuickRhiItem`).
* **Strict Decoupling:** Links only `svx_desktop_api` (`shared/desktop_api/`) and Qt. Never includes or links anything under `firmware/` (`cuda_core`, `librealsense2`, `spidev`, `libgpiod`, SPI protocol); the network protocol is the sole boundary.
* **Layering:** `src/core/` (Qt-free, host-testable: client session state machine, mesh assembler with cap/index/CRC validation, vertex normals, deviation statistics, colormap LUT, endpoint policy) → `src/qt/` (thin `QObject`/QML adapters: `DeviceConnection` over `QTcpSocket`, view models, `MeshGeometry`) → `qml/` + `shaders/`.
* **3D Rendering:** Qt Quick 3D `View3D` with a custom `QQuick3DGeometry` (interleaved 32-byte vertex: position, normal, `UV0` = {deviation mm, valid flag}; 32-bit indices; explicit bounds) and a `CustomMaterial` heatmap shader sampling a 256×1 diverging colormap texture with uniform-driven range/tolerance (no buffer re-upload on range changes); NaN deviation renders as "no data" grey; `View3D.pick()` for point deviation probing. Targets ≥ 1 M triangles interactive.
* **Connectivity:** Endpoint order `192.168.55.1:47800` (USB0) → `solvox.local:47800` (mDNS) → manual IP; identical behavior over USB and GbE. LAN pairing via physical-presence confirmation on the device; 128-bit token persisted per device. A generic `--endpoint host:port` / `SVX_DEVICE_ENDPOINT` override precedes the default order (used by the SIL; the client has no simulator knowledge).
* **Export:** Device-authoritative (`ExportRequest` → bulk file transfer → saved via QML `FileDialog`); the client never re-implements STL/OBJ/PLY writers.
* **Dev Tooling:** `tools/mock_device/` (Qt Network + `desktop_api`) serves synthetic meshes/heatmaps/status for client development without hardware; full-system integration without hardware uses the SIL (`sim/`).

### SIL Simulation Tooling (`sim/`, `shared/sim_api/`) — Development Only

Desktop-Linux Software-in-the-Loop running the real STM32 firmware (`src/app` + `src/osal` on the FreeRTOS POSIX port + `src/hal_sim`), the real `scanner_app` (`platform=sim`) with `cuda_core` (`cpu_ref` or desktop GPU), the real desktop client, and a virtual hardware/3D scene. Not a product domain; never shipped in Yocto images or the STM32 binary.

* **Dependency direction:** `sim/` → `shared/sim_api` + `shared/desktop_api` only; `hal_sim` and `scanner_app/src/platform/sim` → `shared/sim_api`; nothing in `src/app`, `src/osal`, `src/hal`, `src/hal_stm32`, `scanner_app/src/platform/jetson`, or `apps/` includes `sim_api`.
* **`hal_sim` (firmware side):** non-FreeRTOS I/O pthread (all signals blocked, `epoll`) → SPSC/atomics → `VirtualNvic` pending mask dispatched from `vApplicationTickHook()` (genuine tick-ISR context, `*FromISR()` only, ≤ 1 tick latency). Steppers use a **command-rate model**: the exact `StepBurst` DMA period table is forwarded to the plant and one `timerfd` fires the burst-complete IRQ (no per-step timers). Encoder, limit switches, E-stop sense, power button, rotary/buttons come from the plant; OLED framebuffer is mirrored; Debug CLI uses a PTY; IWDG expiry → `_exit(70)` (launcher restart). `--plant=loopback` provides an ideal built-in plant before `sim/` exists. All `hal_sim` buffers are static; only libc/pthread internals may allocate.
* **World (`solvox-sim`, headless):** C++20; Embree 4 CPU ray casting, tinyobjloader + STL reader, JSON scenes. Models turntable + tilt axes (2nd-order load compliance → real settling, hard stops, lost steps, latching E-stop cutting `EN`), STL/OBJ targets on a turntable/table/back-wall scene, and a synthetic D415 (calibrated intrinsics, 55 mm baseline, Disparity-Shift valid window, σ_z = z²σ_d/(fB), depth-unit quantization, left invalid band, right-imager occlusion, rolling-shutter row bands, exposure-window motion invalidation, seeded RNG). Ground truth (`gt.jsonl`) is never visible to `scanner_app`.
* **Optional GUI (`solvox-sim-gui`, `SVX_SIM_GUI=ON`):** separate Dear ImGui + GLFW + OpenGL 3.3 process (3D scene, depth view, OLED mirror, E-stop/power/UI/rotary injection); `solvox-simctl` offers the same injections headlessly.
* **Launcher (`solvox-sil`):** `--scenario`, `--sim-link-mode=usb|lan|both` (binds `127.0.0.1:47800` USB class / `127.0.0.2:47800` LAN class), `--cuda=cpu_ref|cuda`, `--gui`, `--seed`; run dir `$XDG_RUNTIME_DIR/solvox-sil/<id>/` holding all sockets, PTY link, `data/`, logs; ordered start/stop and STM32 restart on watchdog/`resetStm32`.
* **Clock & determinism:** all processes share `CLOCK_MONOTONIC` in real time; models are deterministic (seeded); system-level E2E assertions are event/tolerance-based.
* **Verification role:** SIL ("Tier S") supplements and never replaces Tier 1/2/3; desktop GPU results are not accuracy or RAM evidence for the Jetson.

## 4. Interface Contracts

### 4.1 Communication Protocol: Jetson <-> STM32 (`firmware/shared/protocol/`)

* **Transport:** Full-duplex **SPI** (`SPI0` / `/dev/spidev0.0`: Jetson Nano = Master @ 1.8 V, STM32G431 = DMA Slave @ 3.3 V via `TXU0304` + 1-channel unidirectional level shifter) + dedicated **`DATA_READY` IRQ GPIO** (`STM32 -> Jetson`, monitored via **`libgpiod` v1 API**) to signal asynchronous events (`MOTION_READY`, UI buttons, faults, shutdown requests) without continuous polling.
* **Next-Transfer SPI Slave Reply Semantics:** Because the STM32 operates as a DMA SPI Slave, its reply to a master command or asynchronous event is preloaded into the TX DMA buffer and clocked out on the **next** master SPI transfer (initiated when `DATA_READY` asserts or via a follow-up transfer).
* **Framing & Wire Format:** CS-framed **fixed-size binary SPI DMA frames** (e.g., 64 B MTU; no COBS required) with **CRC-16-CCITT** checksum, sequence number, explicit `ACK`/`NACK`, **little-endian** wire encoding, and explicit byte-level serialization/deserialization (never cast raw byte buffers to `#pragma pack` structs).
* **Header-Only Definition:** Shared C++20 header in `firmware/shared/protocol/messages.hpp` (used by both Jetson and STM32, 100% host-testable).
* **Core Messages:**
  * Jetson -> STM32: `PROTOCOL_VERSION` handshake, `PING` / periodic heartbeat-keepalive (for STM32 host-loss timeout), `HOME_ALL`, `MOVE_TO(turntable_mdeg, tilt_mdeg, settle_ms)`, `SET_LED(pwm_0_1000)`, `EMERGENCY_STOP` (software secondary protection), `GET_STATUS`, scan progress/status display updates (for STM32 OLED, including PC-link IPv4 addresses and LAN pairing prompt), clean-shutdown acknowledgement.
  * STM32 -> Jetson: `PROTOCOL_VERSION` reply, `ACK`, `NACK(error_code)`, `MOTION_READY(actual_turntable_mdeg, actual_tilt_mdeg)`, `STATUS(state, fault_flags, temp_c)`, UI button events, clean-shutdown request.

### 4.2 ABI Boundary: `scanner_app` (C++20) <-> `cuda_core` (CUDA 10.2 / C++14)

* **Session-Level C-ABI:** Pure `extern "C"` interface (`cuda_core_api.h`) valid across **C11, C++14, and C++20** (`#ifdef __cplusplus extern "C" { #endif`, `<stdint.h>`, `<stddef.h>`), exposing coarse session operations (**`create` → `integrate` → `extract_mesh` → `align_and_compare` → `destroy`**) while keeping filtering, background cropping, and ICP internal. Uses explicit error codes (`svx_status_t`), opaque handles (`svx_tsdf_handle_t`), and flat POD structs (`svx_depth_frame_t`, `svx_pose_se3_t`, `svx_mesh_view_t`).
* **Pose & Calibration Ownership:** `scanner_app` owns camera-to-turntable extrinsic calibration and converts STM32 encoder/step angles into the initial `SE(3)` pose; `cuda_core` refines the pose via GPU-ICP and owns CAD-to-scan alignment. The deviation output of `align_and_compare` is index-aligned with the welded mesh from `extract_mesh` so `scanner_app` can stream it to the desktop client without re-mapping.
* **Ownership:** Every handle or buffer allocated by `cuda_core` must have an explicit `svx_*_destroy()` / `svx_*_free()` function—`scanner_app` (GCC 11) must never `free()`/`delete` memory allocated by `cuda_core` (GCC 8).
* No STL types may cross this boundary.

### 4.3 Desktop Protocol: PC <-> Jetson (`shared/desktop_api/`)

* **Transport:** Single TCP connection to port `47800` over the `USB0` Ethernet gadget (`192.168.55.1`) or GbE (`solvox.local`). Chosen over gRPC (heavy Yocto/desktop dependency chain, 4 MB message default, ~20–40 MB RSS) and WebSocket (no browser client remains).
* **Framing:** 24-byte little-endian header (`magic "SVXD"`, `headerVersion`, `type`, `requestId`, `payloadLength`, `payloadCrc32c`, `flags`, `reserved`); CRC-32C per payload; control payloads ≤ 64 KiB; bulk transfers as `BulkBegin` → `BulkChunk` (≤ 256 KiB) → `BulkEnd(totalCrc32c)` / `BulkCancel`. Lengths are validated against per-type caps before any allocation; any framing error closes the connection.
* **Header-Only Contract:** `shared/desktop_api/include/svx/desktop_api/*.hpp` (C++20, Qt-free, OS-free, allocation-free codec; explicit LE byte serialization, never packed-struct casts), compiled by `scanner_app` (GCC 11) and the desktop client; byte-level spec in `docs/desktop_api_spec.md`.
* **Versioning:** `Hello`/`HelloAck` exchange `API_VERSION_MAJOR.MINOR`; major mismatch → `Nack(Incompatible)`; minor versions are additive (unknown types → `Nack(Unsupported)`, trailing payload bytes ignored).
* **Sessions & Safety:** Exclusive control lease (one `Controller`, other clients `Observer`); 1 Hz `Ping`, 5 s timeout drops the session and lease; LAN clients require a device-issued pairing token. Client loss never stops the STM32 heartbeat; motion safety remains hardware E-stop + STM32 watchdog.
* **Messages:** Control (`Hello`, `PairingRequest`, `AcquireControl`/`ReleaseControl`, `StartScan(ScanParams)`, `AbortScan`, `HomeAll`, `SetLed`, `RunCompare(meshId, cadId)`, `SubscribePreview`, `CadUploadBegin`, `MeshDownloadRequest`, `ExportRequest(format, withDeviation)`); Device → PC (`HelloAck`, `Status`, `PreviewFrame` (JPEG), `Event`, `ScanResult`, `CompareResult(CompareStats)`, `CadUploadResult`, `ShutdownNotice`, `Nack`).
* **Mesh Wire Format:** `MeshDescriptor` (vertex/triangle counts ≤ 2 M / 4 M, attribute mask, bbox in mm) followed by sections: positions `f32×3`, indices `u32×3`, deviation `f32` (NaN = no correspondence). Normals are computed client-side.
* **Bounded Memory:** Sender pulls chunks only when the socket is writable (`SO_SNDBUF` 256 KiB); control/telemetry frames are prioritized between bulk chunks; uploads stream to NVMe (≤ 100 MiB CAD).

### 4.4 SIL IPC Contract (`shared/sim_api/`, development only)

* Header-only C++20, OS-free, allocation-free, exception-free codec (compiles under STM32 host flags); explicit LE serialization; 16-byte header (`"SVXS"`, `u16 versionMajor`, `u16 type`, `u32 payloadLength`, `u32 seq`); datagrams ≤ 4096 B; `Hello` version handshake per socket (major mismatch → close).
* Transport: `AF_UNIX SOCK_SEQPACKET` sockets in the run dir. `spi0.sock` (stm32-sim server): one datagram = one CS frame (`SpiTransfer` → `SpiTransferReply`), reply = TX shadow buffer published before CS assert (**next-transfer semantics**); dead slave ⇒ master returns all-`0xFF` MISO; wrong lengths model DMA framing faults. `drdy.sock`: `GpioEdge{level, rising, tNs}` (+ current level on connect). `plant.sock` (world server): `StepBurst`, `StepStop`, `OutputState`, `OledFrame` ↔ `InputState`, `FaultInject`. `cam.sock`: `CameraOpen`/`CameraConfig` ↔ `CameraOpened` (+ `memfd` ring via `SCM_RIGHTS`) and `FrameReady{slot, frameId, gen}` (seqlock slot header, drop on overwrite). `control.sock`: injection, scene, subscriptions, ground truth.

## 5. Proposed Repository Structure (Agentic-Ready)

```text
solvox/
├── .clang-format                  # Repository-wide C/C++/CUDA formatting rules
├── .clang-tidy                    # Root static analysis config (with domain-specific nested overrides)
├── .cmake-format.json             # Repository-wide CMake formatting rules
├── CMakePresets.json              # Root presets: stm32-debug, stm32-release, stm32-host-test, stm32-sim, jetson-host-test, jetson-cuda-build, sim-host-test, sil, jetson-cuda-sim, sim-gui, desktop-host-test, desktop-debug, desktop-release
├── .devcontainer/                 # Reproducible build environment (arm-none-eabi, CMake, Ninja, pinned clang-format & clang-tidy)
├── .github/
│   ├── copilot-instructions.md    # Global project rules & verification commands
│   └── agents/                    # embedded-lead, architect, implementer, host-tester, embedded-reviewer
├── tools/
│   ├── clang-tidy/                # Custom clang-tidy plugin (custom-style)
│   └── mock_device/               # Qt-based mock Solvox device server (desktop_api) for client development
├── docs/
│   ├── PROJECT_SPEC.md            # This document
│   ├── goal.jpeg                  # Desired end-result visual
│   ├── jetson_bringup.md          # Verified Jetson P3448-0000 QSPI -> NVMe boot & PCIe signal-integrity notes
│   ├── protocol_spec.md           # Detailed bit/byte spec of the Jetson <-> STM32 SPI protocol
│   └── desktop_api_spec.md        # Byte-level spec of the PC <-> Jetson desktop_api TCP protocol
├── hardware/                      # KiCad project (4-layer carrier PCB, BOM, Gerber, power-sequencing notes)
├── shared/
│   ├── desktop_api/               # Header-only PC <-> Jetson TCP contract (framing, CRC-32C, messages, mesh wire format) + tests
│   └── sim_api/                   # Dev-only header-only SIL IPC contract (SPI/DRDY, plant, camera ring, control) + tests
├── apps/
│   └── desktop_client/            # Qt 6 Quick / Quick 3D desktop app (src/core Qt-free, src/qt, qml, shaders, tests)
├── sim/                           # Dev-only SIL world: core, world, d415, apps (solvox-sim/-simctl/-sil), optional gui, scenarios, assets, tests
└── firmware/
    ├── shared/
    │   └── protocol/              # Header-only fixed-size SPI frames + CRC-16-CCITT + message structs
    ├── stm32/                     # Target 1: STM32G431 FreeRTOS C++20 (static allocation)
    │   ├── src/app/               # Host-testable logic (motion, state machine, parser; no HAL/OSAL/FreeRTOS)
    │   ├── src/osal/              # FreeRTOS abstraction layer (static tasks, queues, timers, sync)
    │   ├── src/hal/               # Platform-neutral HAL contract headers (declarations + ISR callbacks only)
    │   ├── src/hal_stm32/         # STM32G4 LL drivers (SPI slave DMA, debug UART DMA, TIM PWM/DMA, TMC2209, OLED), ISRs & startup
    │   ├── src/hal_sim/           # Linux POSIX SIL HAL (VirtualNvic, SPI/DRDY sockets, plant client, PTY CLI, OLED mirror)
    │   └── tests/                 # GoogleTest + GoogleMock host unit tests
    └── jetson/                    # Target 2: NVIDIA Jetson Nano software & Yocto BSP
        ├── cuda_core/             # CUDA 10.2 library (nvcc + GCC 8, sm_53, session C-ABI, CPU reference tests)
        ├── scanner_app/           # C++20 app (librealsense2, spidev + libgpiod v1, calibration, scan orchestrator, export, desktop_link TCP server; src/platform/{jetson,sim})
        ├── yocto/
        │   └── meta-solvox/       # Custom Yocto layer (machine + pinmux, DTS w/ PCIE0 + SPI0 + USB0 device + GbE, U-Boot, USB gadget/networkd/avahi, recipes)
        └── tests/                 # Tier 1 CPU-reference + mock camera/motion host tests
```

## 6. Test & Verification Strategy (Agent Obligations)

Every code change made by agents must be automatically verifiable without physical hardware using the root `CMakePresets.json` (plus Dockerized CUDA compile gate and Yocto parse checks where applicable):

1. **`firmware/shared/protocol` & `firmware/stm32/src/app`:** 100% natively compilable on the host (`cmake --build --preset stm32-host-test && ctest --preset stm32-host-test --output-on-failure`) with GoogleTest (fuzzing for fixed-size SPI frames/CRC-16, next-transfer reply semantics, kinematics/ramp tests, fault/heartbeat-timeout/shutdown scenarios).
2. **`firmware/stm32` Cross-Compile:** After every `firmware/stm32` edit, `cmake --build --preset stm32-debug` must succeed cleanly (`-Werror`, verify 128 KB Flash / 32 KB SRAM budget).
3. **`firmware/jetson/cuda_core` & `firmware/jetson/scanner_app` (3-Tier CUDA Verification Strategy):**
   * **Tier 1 (Host automated):** CPU reference implementation compiled and verified on any developer host via `cmake --build --preset jetson-host-test && ctest --preset jetson-host-test --output-on-failure` (synthetic depth images, background/turntable cropping, TSDF/ICP/CAD-alignment/base-closure math, memory-pool limit checks, `ICamera`/`IMotionController` mocks, `shared/desktop_api` codec tests, and socket-free `LinkSession` tests with `IScanService`/`IPairingAuthority`/`IFrameSink` mocks).
   * **Tier 2 (Compile-only automated):** `nvcc` + GCC 8 (`sm_53`, C++14) compile gate running inside a **CUDA 10.2 Docker container** (e.g., `jetson-cuda-build` preset / Dockerized compile command) to catch CUDA 10.2 / C++14 / `sm_53` regressions before hardware testing.
   * **Tier 3 (On-device manual):** Manual on-Jetson integration, GPU kernel execution, and system-wide 4 GB shared RAM verification. Desktop SIL (`sil`, `jetson-cuda-sim`) supplements but never replaces Tier 1–3.
4. **`firmware/jetson/yocto/meta-solvox`:** Whenever Yocto recipes, machine/pinmux configs, or `.dts` files are modified, run recipe/DTS syntax checks and a `bitbake` parse check (including the USB gadget/network/avahi recipes and kernel config fragment; check fragment symbols with `bitbake -c kernel_configcheck linux-tegra`).
5. **`shared/desktop_api` & `apps/desktop_client` (Desktop Verification):**
   * **Headless (no Qt SDK required, CI-mandatory):** `cmake --build --preset desktop-host-test && ctest --preset desktop-host-test --output-on-failure` (codec round-trip/fuzz/caps, `src/core` mesh assembly, normals, deviation stats, client session state machine).
   * **Qt build (requires Qt ≥ 6.5 via `SVX_QT6_PREFIX`):** `cmake --build --preset desktop-debug && ctest --preset desktop-debug --output-on-failure` (QtTest view-model tests with `QT_QPA_PLATFORM=offscreen`), plus `cmake --build --preset desktop-debug --target all_qmllint` and `qmlformat -i` on modified `.qml` files.
   * **Decoupling gate:** `grep -rEn '#include .*(cuda_core|librealsense2|spidev|gpiod|firmware/)' apps/ shared/desktop_api/` and `grep -rEn '#include <Q' firmware/` must both return nothing; additionally `grep -rEn 'sim_api|hal_sim' firmware/stm32/src/app firmware/stm32/src/osal firmware/stm32/src/hal firmware/stm32/src/hal_stm32 firmware/jetson/scanner_app/src/platform/jetson apps/` and `grep -rEn '#include .*(firmware/|apps/)' sim/ shared/sim_api/` must return nothing.
6. **Formatting & Static Analysis (All Modified C/C++ Files):** Run `clang-format -i` on all modified C/C++/CUDA files (including `.cu`/`.cuh`) and `clang-tidy` against the preset compile database (`build/stm32-host-test`, `build/stm32-debug` with `--extra-arg=--sysroot=<arm-none-eabi-sysroot>` for `src/{hal_stm32,osal}`, `build/stm32-sim` for `src/{hal,hal_sim,osal}`, `build/sim-host-test` for `sim/` and `shared/sim_api/`, `build/sil` for `scanner_app/src/platform/sim/`, `build/jetson-host-test`, `build/desktop-host-test` for `shared/desktop_api` and `apps/desktop_client/src/core`, or `build/desktop-debug` for `apps/desktop_client/src/qt` after a full build so MOC/QML type-registration headers exist, loading `custom-style.so` when built). `.cu`/`.cuh` files use `clang-format` + Tier 2 `nvcc` compile gate only (no `clang-tidy`); `cuda_core` CPU-reference targets build with `CXX_STANDARD 14`, and `scanner_app`/tests include `cuda_core/include` as `SYSTEM` so `cuda_core_api.h` is linted under `cuda_core`'s C++14 config. Generated Qt sources (`*_autogen/`, `moc_*`, `qrc_*`, `*_qmltyperegistrations.cpp`) are never linted (`ExcludeHeaderFilterRegex` excludes `build/`). Zero `clang-tidy` warnings are required (`WarningsAsErrors: "*"`), `// NOLINT` suppressions are permitted only when naming specific check(s) with a technical justification, and `CMakePresets.json` (`stm32-host-test`, `stm32-debug`, `stm32-sim`, `jetson-host-test`, `sim-host-test`, `sil`, `jetson-cuda-sim`, `desktop-host-test`, `desktop-debug`, `desktop-release`) must enable `CMAKE_EXPORT_COMPILE_COMMANDS=ON` with `"binaryDir": "${sourceDir}/build/${presetName}"`.
7. **SIL (development-only, Tier S):** `cmake --build --preset stm32-sim && ctest --preset stm32-sim --output-on-failure` (firmware on FreeRTOS POSIX port vs. gtest SPI master/fake plant) whenever `firmware/stm32`, `firmware/shared/protocol`, or `shared/sim_api` changes; `cmake --build --preset sim-host-test && ctest --preset sim-host-test --output-on-failure` for `sim/`/`shared/sim_api`; `cmake --build --preset sil && ctest --preset sil -L sil-e2e --output-on-failure` (GPU-free, Qt-free, CPU-reference end-to-end: handshake/heartbeat, stop-and-go scan with ground-truth frame-discard check, E-stop, power-button shutdown, USB-trust vs LAN pairing, SPI fault injection, homing). `jetson-cuda-sim` and `sim-gui` are manual only. Standard PR CI stays GPU-free and needs no desktop graphics stack.

## 7. Project Phases & Milestones (Orchestrator Roadmap)

* **Milestone 1 – Foundation, Protocol & Parallel Jetson Boot Bring-Up:**
  * Repo setup, DevContainer, `CMakePresets.json`, `.github/copilot-instructions.md`.
  * Specification & implementation of `firmware/shared/protocol` including full host tests.
  * Specification & header-only implementation of `shared/desktop_api` (PC <-> Jetson TCP contract) + `docs/desktop_api_spec.md` + host tests; `desktop-host-test` preset (Qt-free) and gated `desktop-debug`/`desktop-release` presets.
  * **In parallel:** Jetson QSPI → U-Boot → M.2 NVMe boot is **hardware-proven on stock L4T R32.7.6** (`P3448-0000`, Gen2 x4 error-free on a direct M.2 carrier; see `docs/jetson_bringup.md`); remaining bootloader de-risk item is clean QSPI NOR flashing via `USB0` Force Recovery.
  * SIL architecture decision only: HAL split (`src/hal` contract, `src/hal_stm32`, `src/hal_sim`), `.clang-tidy` relocation, docs/agents; no simulator code.
* **Milestone 2 – STM32 Firmware (Host-Simulated & on Nucleo-G431RB):**
  * S-curve motion planner, hardware timer PWM/DMA burst `STEP` generation, stop-and-go state machine, TMC2209 UART driver, heartbeat/safety watchdog, power-button & clean-shutdown coordination, OLED pages for PC-link IP addresses and LAN pairing prompt.
  * SIL firmware: `src/hal` contract + `FreeRTOSConfig.h` CM4/POSIX split, `src/hal_sim` with `--plant=loopback`, `shared/sim_api` v1.0 (SPI/DRDY/plant/control), `stm32-sim` preset + harness tests (`stm32-debug` size unchanged).
* **Milestone 3 – Yocto BSP & Custom Carrier Bring-Up Prep:**
  * Minimal image with `meta-tegra` (Kirkstone), custom Yocto machine definition + bootloader pinmux configuration (`SPI0`, `DATA_READY` GPIO, `PCIE0`), CUDA 10.2, GCC-8/GCC-11 split, `librealsense2` (RSUSB), `libgpiod` v1, and `meta-tegra` NVMe boot verification via U-Boot distro-boot with pinned QSPI DTB (or explicit `FDT` in `extlinux.conf`).
  * PC Link de-risk on the P3449 DevKit (micro-USB `USB0` + RJ45): kernel config fragment, ConfigFS RNDIS+ECM gadget, `systemd-networkd` bridge/DHCP server, `avahi-daemon`, driverless enumeration on Windows 11/macOS/Linux, and confirmation that `FORCE_RECOVERY*` flashing via `USB0` is unaffected.
  * **Parallel SIL track:** headless `sim/` world (scene, axis plant, D415 model, `memfd` ring, control socket, `solvox-simctl`), `sim_api` camera messages (minor bump), `sim-host-test`.
* **Milestone 4 – CUDA Pipeline, Extrinsic Calibration & Scanner App:**
  * Temporal filtering, background/turntable volume cropping, Voxel Hashing TSDF, **camera-to-turntable extrinsic calibration model** (in `scanner_app`), encoder-assisted GPU-ICP, Marching Cubes + watertight base closure, CAD-to-scan alignment + deviation heatmap, STL/OBJ/PLY export.
  * SIL integration: `svx_cuda_core_cpuref` C-ABI packaging, `scanner_app` `src/platform/{jetson,sim}`, `solvox-sil` launcher, `sil` preset + `sil-e2e` scenarios, manual `jetson-cuda-sim`; optional `solvox-sim-gui`.
* **Milestone 4b (parallel track) – PC Link & Desktop Client:** `scanner_app` `desktop_link` server (LinkSession, epoll server, bulk mesh/export/CAD streaming, preview JPEG, pairing), `tools/mock_device`, and Qt 6 Quick desktop client (core, Quick 3D heatmap renderer, scan/inspect/compare/export views). SIL PC-link flows: `--listen`/`--trust-cidr` policy, client `--endpoint`, `--sim-link-mode=usb|lan|both` E2E (trust, pairing via OLED mirror, control lease, bulk downloads).
* **Milestone 5 – Custom 4-Layer Carrier PCB (KiCad):**
  * Schematic (dedicated hardware power sequencer + always-on STM32 power-button/clean-shutdown, 12 V -> 5 V/3.3 V, M.2 Key-M, USB 3.0, USB0 "PC Link" Type-C (UFP Rd, VBUS sense-only with Ioff isolation, HS ESD, shared with FC_REC recovery), RJ45 GbE MagJack (integrated magnetics, Bob Smith, LEDs, 100 Ω MDI), dual-UART USB-C debug console with `Ioff`-protected level shifters, `TXU0304` + 1-channel unidirectional level shifter, `NRST`/`BOOT0` STM32 update lines, hardware E-stop on TMC2209 `EN`, STM32G431 + 2x TMC2209), impedance-controlled layout with direct `PCIE0` x4 M.2 routing and no riser cable (Gen2 x4 proven error-free on a direct M.2 carrier), bring-up & machine/pinmux/DTS adaptation (`PCIE0` x4, `SPI0`, `xudc` device role + VBUS extcon, PCIe root port 1 (GbE) kept enabled).
* **Milestone 6 – Full-System Integration & Accuracy Validation:**
  * End-to-end system integration, reference-artifact accuracy measurement (**v1 Precision Mode:** ≤ 20 cm at 0.3–0.5 mm; **Extended Mode:** up to ~45 cm at ~1.0 mm), Tier 3 on-device system-wide 4 GB RAM verification, PC Link validation (USB0 and GbE throughput, discovery, pairing, reconnect), Tier 3 RAM verification with an active desktop client during compare + download, and desktop client packaging (`windeployqt`/`macdeployqt`/AppImage).
  * SIL ↔ Tier 3 correlation (same scenarios on hardware vs SIL), D415 noise model calibration from real captures.