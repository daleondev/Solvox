# VoxelBench – Global Copilot & Project Rules

This repository contains the **VoxelBench** project (autonomous 3D scanning & CAD inspection station). Always read `docs/PROJECT_SPEC.md` first for architectural or interface questions.

## 1. Domains & Strict Architectural Boundaries
The monorepo is divided into 4 software domains + 1 shared protocol contract. Code may only cross domain boundaries via defined contracts:
- **`shared/protocol/`:** Header-only C++20 (COBS + CRC-16-CCITT + message structs). Shared by firmware and host. No platform dependencies, no heap allocation, little-endian wire encoding, explicit byte serialization (no packed-struct pointer casts), and fixed static max frame size.
- **`firmware/` (STM32G431 Bare-Metal C++20):** Strict separation between `src/app/` (platform-independent, 100% host-testable) and `src/hal/` (STM32G4 LL drivers).
- **`host/cuda_core/` (CUDA 10.2 / C++14 / `sm_53`):** Must compile with `nvcc` + **GCC 8**. Exposes exclusively an `extern "C"` POD interface (`cuda_core_api.h`, valid in C11/C++14/C++20) with explicit `vb_*_destroy()` / `vb_*_free()` ownership functions. No STL types across the ABI boundary!
- **`host/scanner_app/` (Host C++20 / GCC 11+):** Links against `cuda_core` and `librealsense2` (`-DFORCE_RSUSB_BACKEND=ON`).
- **`yocto/meta-voxelbench/`:** Yocto Kirkstone (4.0 LTS) + `meta-tegra` (`kirkstone-l4t-r32.7.x`), L4T Kernel 4.9, boot via QSPI -> M.2 NVMe (`PCIE0` x4). Never modify upstream layers (`poky`, `meta-tegra`); keep all customizations in `yocto/meta-voxelbench/` via `.bbappend` files and custom recipes.

## 2. Hard Embedded Rules (`firmware/` & `shared/protocol/`)
- **Hardware Limits:** `STM32G431CBT6`/`CBU6` — **128 KB Flash, 32 KB SRAM**.
- **Compiler Flags:** `-std=c++20 -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -fno-exceptions -fno-rtti -Wall -Wextra -Wconversion -Wdouble-promotion -Werror`.
- **Memory (Unconditional):** No dynamic heap allocation anywhere (`new`, `malloc`, `std::vector`, `std::string`, `std::function`, etc.—not even during initialization). Use `etl::` (Embedded Template Library) or fixed-size static arrays.
- **Real-Time & ISRs:** No blocking delays, no I/O, and no non-reentrant calls in ISRs. Use `std::atomic` and lock-free SPSC ring buffers for ISR ↔ main-loop synchronization; reserve `volatile` strictly for MMIO hardware registers.
- **Safety:** All motor movements must respect limit switches, hardware watchdog, and host communication timeouts.

## 3. Hard CUDA Rules (`host/cuda_core/`)
- **Target Architecture & Compatibility:** Target Jetson Nano Maxwell **`sm_53`** (`-gencode arch=compute_53,code=sm_53`). No C++17/20 features or Volta+ warp primitives in `.cu` files or internal CUDA headers (limit: CUDA 10.2 / GCC 8 / C++14).
- **Memory Budget:** The Jetson Nano has 4 GB shared RAM. Never allocate the TSDF volume as a dense 3D array—**Voxel Hashing (Sparse TSDF)** with a configurable limit (default max 1.5 GB) backed by explicit `cudaMalloc` pool tracking is mandatory (avoid uncontrolled `cudaMallocManaged` thrashing).
- **ABI Ownership:** `cuda_core_api.h` must compile cleanly as C11, C++14, and C++20 (`#ifdef __cplusplus extern "C"`). Never `free()`/`delete` `cuda_core` allocations from `scanner_app`; always provide and call `vb_*_destroy()` / `vb_*_free()`.

## 4. Mandatory Verification After Code Changes
Run the appropriate presets from the repository root (`CMakePresets.json`) after every change before marking a task complete:
- **Firmware / Protocol:**
  ```bash
  cmake --build --preset host-test && ctest --preset host-test --output-on-failure
  cmake --build --preset target-debug
  ```
- **Host / CUDA:**
  ```bash
  cmake --build --preset host-app-test && ctest --preset host-app-test --output-on-failure
  ```