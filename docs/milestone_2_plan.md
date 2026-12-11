# Milestone 2 Implementation Plan: Protocol Definition — STM32 ↔ Jetson (SPI)

> **Target Specification:** `docs/PROJECT_SPEC.md` (§2.2, §3.1, §4.1, §5, §6, §7 Milestone 2, §8)
> **Contract Artifact:** `docs/protocol_spec.md` & `src/firmware/shared/protocol/` (`svx::firmware::protocol`)
> **Status:** Ready for Implementation
> **Milestone Exit Gate:** All Milestone 2 exit criteria in `docs/PROJECT_SPEC.md` §7 verified inside the pinned DevContainer (`./scripts/devcontainer.sh run ...`) with green CI checks on a PR into `develop`.

---

## 1. Overview, Scope & Architectural Constraints

### 1.1 Goal of Milestone 2
Milestone 2 (**"Protocol Definition: STM32 ↔ Jetson (SPI)"**) locks down the deterministic, safety-aware binary communication contract between the **NVIDIA Jetson Nano** (`SPI0` Master @ 1.8 V, `/dev/spidev0.0` + `libgpiod` v1 edge monitor on `DATA_READY`) and the **STM32G431** (`SPI` DMA Slave @ 3.3 V) before either side's runtime state machines are built in Milestones 4 and 7:

1. **Authoritative Wire-Format Specification (`docs/protocol_spec.md`):** Bit- and byte-accurate specification of the CS-framed fixed-size **64-byte SPI DMA frame**, header layout, `PROTOCOL_VERSION` handshake, **CRC-16/CCITT-FALSE** parameters and check vector (`"123456789"` → `0x29B1`), sequence/acknowledgement rules, **next-transfer SPI slave reply semantics** (including `DATA_READY` assert/deassert timing diagrams and simultaneous command/event collision resolution), periodic heartbeat and STM32 host-loss timeout, full §4.1 message catalog (motion, status/faults/limits/E-stop, OLED status with PC-link IPv4 addresses and LAN pairing prompt, UI rotary/button events, and clean-shutdown coordination), and explicit exclusion of hardware sync timestamps (`timestamp_us`) on `MOTION_READY`.
2. **Header-Only Zero-Heap C++20 Codec (`src/firmware/shared/protocol/`):** Allocation-free, exception-free, RTTI-free, OS/HAL-independent headers in namespace `svx::firmware::protocol` providing explicit little-endian byte serialization (zero `#pragma pack` or `reinterpret_cast` struct overlays), `constexpr` CRC-16/CCITT-FALSE computation, strongly typed message structures with compile-time `static_assert` size/offset verification, structured encode/decode result types, and a deterministic next-transfer SPI slave staging helper.
3. **Exhaustive Host Verification & Fuzz Suite (`src/firmware/shared/protocol/tests/`):** GoogleTest suite verifying golden wire-byte vectors for all 20 message types, CRC-16 check vector, exhaustive 512-bit single-bit-flip detection across full frames, ≥ $10^6$-iteration deterministic pseudo-random fuzzing, malformed/truncated/oversized/`nullptr`/all-`0x00`/all-`0xFF`/non-zero-padding rejection, 16-bit sequence rollover, version-mismatch `NACK` generation, and multi-transfer SPI slave reply simulation.
4. **Cross-Domain Target & Static-Analysis Verification:** Clean compilation of all protocol headers in `motion-stm32-{debug,release}` (Cortex-M4F `-Werror -Wconversion -Wdouble-promotion -fno-exceptions -fno-rtti`, 0 heap symbols verified by `scripts/verify_stm32_elf.py`), `motion-desktop-{debug,release}`, and `scanner-desktop-{debug,release}`, plus zero warnings under `scripts/format.sh --check`, `scripts/check_boundaries.sh`, and `scripts/run_clang_tidy.py` (`--host-only` and `--arm-only` with `custom-style.so`).

### 1.2 Current Repository Baseline & Dependencies
* **Upstream Milestone Dependencies:** Milestone 1 (completed: `.devcontainer/`, `scripts/*.sh` & `scripts/*.py`, `CMakePresets.json` orthogonal matrix, `custom-style.so` plugin, STM32 bare-metal ELF/zero-heap gate, and `ci.yml`).
* **Current Placeholder State (`src/firmware/shared/protocol/`):**
  * `CMakeLists.txt` defines the `svx_firmware_protocol` (`svx::firmware::protocol`) `INTERFACE` library with `cxx_std_20`.
  * The Milestone 1 `include/protocol_placeholder.hpp` is removed and no consumer references it.
  * `tests/test_protocol_smoke.cpp` asserts those two constants under `motion-desktop-*` and `scanner-desktop-*`.
  * `svx::firmware::protocol` is already linked by `svx_firmware_motion` (`src/firmware/motion/CMakeLists.txt`) and `svx_scanner_app` (`src/firmware/scanner/CMakeLists.txt`), and `HeaderFilterRegex` in `.clang-tidy` already covers `src/firmware/shared/protocol/.*`.
* **Downstream Milestones Unblocked:**
  * **Milestone 4:** STM32G431 motion firmware (`src/firmware/motion/app/` protocol handler, `hal/stm32/` SPI Slave DMA + `DATA_READY` GPIO, `hal/desktop/` SIL `spi0.sock`/`drdy.sock`).
  * **Milestone 7:** Scanner application (`src/firmware/scanner/` `ISpiLink` / `IMotionController`, `SpidevLink` over `/dev/spidev0.0` + `libgpiod` v1, `DesktopSpiLink` over `svx::api::simulation`).

### 1.3 Explicitly Out of Scope (Deferred to M3–M12)
* **M3:** PC ↔ Jetson TCP framing (`docs/desktop_api_spec.md`, `src/shared/api/client/`).
* **M4:** STM32 SPI DMA LL driver, FreeRTOS tasks/queues, S-curve motion planner, hardware watchdog, OLED pixel rendering, and `svx::api::simulation` `spi0.sock`/`drdy.sock` transport.
* **M5 & M6:** `cuda_core_api.h` session C-ABI and Maxwell `sm_53` CUDA TSDF/ICP kernels.
* **M7:** Linux `/dev/spidev0.0` `ioctl(SPI_IOC_MESSAGE(1))` wrapper, `libgpiod` v1 `gpiod_line_request_rising_edge_events()` integration, and scanner master state machine.
* **M9 & M10:** Yocto `SPI0`/`DATA_READY` pinmux/DTS and carrier PCB `TXU0304` + 1-channel unidirectional level-shifter schematic/layout (`M10` Custom Carrier PCB & Electrical Bring-up).
* **M11 & M12:** 3D-printed mechanical construction & rig assembly (`M11`) and complete system integration, calibration, and `v1.0.0` release (`M12`).

### 1.4 Domain Boundaries, Resource Budgets & Real-Time Timing Analysis

#### Architectural Boundary Checks
1. **Zero Platform/OS Coupling in `svx::firmware::protocol`:** Uses exclusively freestanding-compatible C++20 standard library headers (`<array>`, `<cstddef>`, `<cstdint>`, `<span>`, `<type_traits>`, `<utility>`). Contains zero FreeRTOS, STM32 CMSIS/LL, POSIX, `spidev`, `libgpiod`, Qt, or `svx::api::simulation` includes.
2. **Hardware Level-Shifting & GPIO Contract Preserved:** Protocol electrical/timing documentation in `docs/protocol_spec.md` preserves the 3 Jetson→STM32 (`SCLK`, `MOSI`, `CS0`) + 2 STM32→Jetson (`MISO`, `DATA_READY`) unidirectional level-shifter topology (`TXU0304` + 1-channel `SN74AXC1T45`/`TXU0101`, never auto-bidirectional `TXB0104`), `libgpiod` **v1** edge monitoring on L4T Kernel 4.9, and physical E-stop cutting TMC2209 `EN` directly in hardware (`EmergencyStop` over SPI is strictly secondary software protection).
3. **Stop-and-Go Camera Synchronization Invariant:** `MotionReady` reports `actualTurntableMdeg` (turntable encoder) and `actualTiltMdeg` (tilt homing + step count) and **omits `timestamp_us`**. Because the RealSense D415 uses a rolling shutter without hardware trigger sync, the Jetson timestamps `MotionReady` receipt on its local `CLOCK_MONOTONIC` and discards frames arriving before `t_rx(MotionReady) + 1 exposure interval`.

#### Memory & Timing Budget

| Resource / Metric | Target Limit | Milestone 2 Design Footprint | Headroom / Margin |
| :--- | :--- | :--- | :--- |
| **STM32G431 Flash** (`128 KiB` = `131,072 B`) | `≤ 131,072 B` | `512 B` `.rodata` (`CRC16_TABLE`) + `~1.2–2.0 KiB` `.text` when full codec instantiated (`< 6 KiB` total M2 ELF) | **> 95% Flash free** for M4 FreeRTOS + motion + OLED |
| **STM32G431 Static SRAM** (`32 KiB` = `32,768 B`) | `≤ 32,768 B` | **`0 B`** global `.data`/`.bss` in protocol headers; caller DMA/staging buffers in M4: `2 × 64 B` DMA + `SlaveChannel<4>` (armed frame, one reply slot, four async slots, cached reply; ≤ `640 B`) | **> 97% SRAM free**; **0 B heap** (`malloc`/`new`/`_sbrk` forbidden) |
| **Jetson Nano Shared RAM** (`4 GiB` total) | System-wide `≤ 4 GiB` | `64 B` TX + `64 B` RX stack buffers per transfer (`0 B` heap, `< 4 KiB` `.text`) | Negligible (`< 0.001%` of 4 GiB budget) |
| **Wire Transfer Duration** (`64 B` = `512 bits`) | Non-blocking DMA | **`64 µs`** @ `8 MHz` SCLK (`128 µs` @ `4 MHz` SCLK); **0 per-byte CPU interrupts** (SPI Slave DMA + CS EXTI/DMA TC IRQ) | `< 1.5%` bus utilization at 10 Hz status + motion |
| **STM32 CRC-16 + Decode/Encode CPU Time** | `< 20 µs` in task context | `62` table lookups (`~600` cycles) + bounds/LE copy ≈ **`3.5–5.0 µs`** @ `170 MHz` Cortex-M4F (runs in protocol task, never inside ISR) | `> 4×` margin; zero jitter on hardware timer PWM/DMA `STEP` bursts |
| **Heartbeat / Host-Loss Detection** | Deterministic motor stop | `HEARTBEAT_PERIOD_MS = 100 ms`; `DEFAULT_HOST_LOSS_TIMEOUT_MS = 500 ms` (`5×` period) | Tolerates up to `4` missed/delayed Linux userspace schedules while stopping motors within `≤ 500 ms` of Jetson crash |

### 1.5 Living Architecture & Spec Impact Classification (`docs/PROJECT_SPEC.md` §8)
* **Target Milestone:** Milestone 2 – Protocol Definition: STM32 ↔ Jetson (SPI).
* **Classification:** **Cross-module contract formalization (`PROTOCOL_VERSION = 1`, v1.0 baseline)** replacing the Milestone 1 placeholder (`src/firmware/shared/protocol/include/protocol_placeholder.hpp`).
* **Same-PR Documentation & Version Updates (`docs/PROJECT_SPEC.md` §8.3–§8.4):**
  * Create `docs/protocol_spec.md` (v1.0).
  * Keep `PROTOCOL_VERSION = 1U` (initial v1 baseline; no consumer behavioral breakage because M4 and M7 are not yet implemented).
  * Update `docs/PROJECT_SPEC.md` §8.4 Architecture Change Log in the same PR with the following entry:

| Date | Milestone | Change | Rationale | Affected contracts / docs |
| :--- | :--- | :--- | :--- | :--- |
| 2026-12-XX | M2 | Formalized `svx::firmware::protocol` v1 (`PROTOCOL_VERSION = 1`): 64 B CS-framed SPI DMA packet (`10 B` LE header + `52 B` zero-padded payload + `2 B` CRC-16/CCITT-FALSE), `Nop`/`Idle` next-transfer slave staging, 20-message catalog, and `100 ms`/`500 ms` heartbeat/host-loss defaults | Establishes deterministic zero-heap wire contract, collision-safe async `DATA_READY` delivery, and rejection of floating-bus `0x00`/`0xFF` frames ahead of M4/M7 | `docs/protocol_spec.md`, `src/firmware/shared/protocol/*`, `docs/PROJECT_SPEC.md` §8.4 |

---

## 2. Complete Wire-Format & C++20 API Design Specification

### 2.1 Fixed-Size 64-Byte SPI DMA Frame Layout & Byte Offsets
Every SPI transaction between Jetson (`SPI0` Master, Mode 0: `CPOL = 0, CPHA = 0`, MSB-first bit order per byte, 8 bits/word) and STM32G431 (DMA Slave) clocks **exactly `FRAME_MTU = 64` bytes** between `CS0` falling edge and `CS0` rising edge. No COBS or byte stuffing is used because `CS0` hardware framing delineates every 64-byte DMA transfer. All multi-byte integers are serialized in **little-endian** byte order (`LSB` at lowest byte address).

```text
Byte Offset:  0       1       2         3         4         5         6       7       8       9
            +-------+-------+---------+---------+---------+---------+-------+-------+-------+-------+
Header      | 0x53  | 0x58  | version | msgType |  flags  | payload |    seq (LE)   |  ackSeq (LE)  |
(10 Bytes)  | ('S') | ('X') |  (1U)   |  (u8)   |  (u8)   | Len(u8) |  u16 [6..7]   |  u16 [8..9]   |
            +-------+-------+---------+---------+---------+---------+-------+-------+-------+-------+
Byte Offset: 10 .. (10 + payloadLen - 1)          (10 + payloadLen) .. 61            62      63
            +-----------------------------------+-----------------------------------+-------+-------+
Body &      |      Active Message Payload       |   Deterministic Zero Padding      |  crc16 (LE)   |
Trailer     |       (0 .. 52 Bytes, LE)         |     (all 0x00, 52 - N Bytes)      |  over [0..61] |
(54 Bytes)  +-----------------------------------+-----------------------------------+-------+-------+
```

| Offset | Size | Field | Wire Type | Value / Validation Rule |
| :-: | :-: | :--- | :-: | :--- |
| `0..1` | `2 B` | `magic` | `u16` LE | Constant `0x5853` (wire `[0] = 0x53` `'S'`, `[1] = 0x58` `'X'`). Deterministically rejects floating-low (`0x0000`) and floating-high/dead-slave (`0xFFFF`) MISO lines. |
| `2` | `1 B` | `version` | `u8` | Wire protocol version (`PROTOCOL_VERSION = 1U`). Validated **after** `magic` and `crc16` so version mismatches emit a deterministic `Nack(UnsupportedVersion)`. |
| `3` | `1 B` | `msgType` | `u8` | `MessageType` enum value (see §2.6). Unknown IDs fail with `DecodeError::UnknownMsgType`. |
| `4` | `1 B` | `flags` | `u8` | Bit 0 (`0x01`): `AckValid` (`ackSeq` acknowledges a peer `seq`). Bit 1 (`0x02`): `PendingEvent` (slave still has ≥ 1 queued frame after this TX; master should perform another transfer). Bits `2..7`: reserved, **must be `0`**. |
| `5` | `1 B` | `payloadLen` | `u8` | Active payload byte count (`0 .. 52`). Must satisfy `payloadLen <= MAX_PAYLOAD_SIZE` (`52`) **and** `payloadLen == expectedPayloadLength(msgType)`. |
| `6..7` | `2 B` | `seq` | `u16` LE | Non-`Nop`/`Idle` sequence starts at 1 and wraps `0xFFFF → 0x0001`, skipping reserved 0. `Nop` and `Idle` use `seq = 0`. |
| `8..9` | `2 B` | `ackSeq` | `u16` LE | When `flags & AckValid` is non-zero, carries the exact `seq` of the peer frame being acknowledged or negatively acknowledged; otherwise `0x0000`. |
| `10..61` | `52 B` | `payload` | `u8[52]` | Bytes `[10 .. 10 + payloadLen - 1]` hold the message-specific payload; bytes `[10 + payloadLen .. 61]` **must be `0x00`** on encode and verified `0x00` on decode (`DecodeError::NonZeroPadding`). |
| `62..63` | `2 B` | `crc16` | `u16` LE | **CRC-16/CCITT-FALSE** computed over bytes `[0 .. 61]` (`62` bytes) and stored little-endian (`[62] = crc & 0xFF`, `[63] = (crc >> 8) & 0xFF`). |

### 2.2 CRC-16/CCITT-FALSE Specification & Error-Detection Properties
* **Algorithm Parameters (Rocksoft™ Model):**
  * **Name:** `CRC-16/CCITT-FALSE` (also known as `CRC-16/AUTOSAR` / `CRC-16/IBM-3740`)
  * **Width:** `16` bits
  * **Polynomial:** `0x1021` ($x^{16} + x^{12} + x^5 + 1$)
  * **Init:** `0xFFFF`
  * **RefIn:** `false`
  * **RefOut:** `false`
  * **XorOut:** `0x0000`
  * **Standard Check Value:** ASCII `"123456789"` (`{0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39}`) → **`0x29B1`** (serialized on wire as `[62] = 0xB1, [63] = 0x29`).
* **Algebraic Coverage Over 64-Byte Frames (`512` bits):** Because `0x1021` factors into $(x + 1)$ times a primitive degree-15 polynomial with period $2^{15} - 1 = 32,767 \text{ bits} \gg 512 \text{ bits}$, CRC-16/CCITT-FALSE achieves **Hamming distance $HD = 4$** across the entire 64-byte frame—guaranteeing 100% detection of all 1-bit, 2-bit, and odd-bit-count errors, all burst errors $\le 16$ bits, and $99.9985\%$ of arbitrary random multi-bit corruptions.
* **Validation Order in `decodeFrame()` (CRITICAL for Deterministic `NACK`s):**
  1. `nullptr` raw-pointer input → `NullBuffer`.
  2. `size < 64` → `TruncatedFrame`.
  3. `size > 64` → `OversizedFrame`.
  4. `magic` check (`[0..1] == 0x5853`): mismatch → `BadMagic` (ignore bus fault without Nack).
  5. `crc16` check: mismatch → `BadCrc`.
  6. `version` check: mismatch → `UnsupportedVersion` with trusted raw sequence/type preserved.
  7. `flags`: reserved bits, master `flags != 0`, or `AckValid = 1` with
     `ackSeq = 0` → `InvalidFlags`.
  8. `ackSeq`: if `AckValid = 0` and `ackSeq != 0` → `UnexpectedAckSeq`.
  9. `payload_len > 52` → `InvalidPayloadLength`.
  10. Unknown `msgType` → `UnknownMsgType`.
  11. Direction check against `FrameDirection expectedDirection`: wrong master/slave message type → `WrongDirection`.
  12. Exact known-message payload length mismatch → `InvalidPayloadLength`.
  13. Zero-padding check → `NonZeroPadding`.
  14. Sequence-role and message semantics/ranges/text/reserved fields → `InvalidPayloadValue`.

### 2.3 Sequence Numbers, Flags, `ACK`/`NACK` Rules & Version Handshake
* **Sequence Counter (`seq`):**
  * Master and Slave each maintain an independent `std::uint16_t` sequence counter; `0` is reserved for `Nop` / `Idle` / uninitialized, the first non-`Nop` frame uses `1`, and `65535` wraps to `1` (skipping `0`).
  * `Nop` uses `seq = 0` and **never** requests an `Ack`.
  * `Idle` (`0x02`) is a stateless Slave DMA filler with `seq = 0`, `ackSeq = 0`, `flags = 0`, and `DATA_READY = LOW`.
* **`Ack` / `Nack` Rules:**
  * Every Master command/request (`HandshakeReq`, `Heartbeat`, `HomeAll`, `MoveTo`, `SetLed`, `EmergencyStop`, `ClearFaults`, `GetStatus`, `SetUiStatus`, `SetPairingPrompt`, `ShutdownAck`) produces **exactly one** immediate Slave reply staged for the next transfer with `flags |= AckValid` and `ackSeq = cmd.seq`:
    * `HandshakeReq` → `HandshakeResp` (or `Nack(UnsupportedVersion)`)
    * `Heartbeat` / `GetStatus` → `StatusResp`
    * `HomeAll` / `MoveTo` / `SetLed` / `EmergencyStop` / `ClearFaults` / `SetUiStatus` / `SetPairingPrompt` / `ShutdownAck` → `Ack` (or `Nack(reason)`)
  * `Nop` **never** produces an `Ack` (prevents infinite `Ack` ping-pong). A CRC failure produces a deterministic `Nack(BadCrc)` with no trusted acknowledgement or rejected-type metadata; `BadMagic` is ignored as a bus fault without Nack.
* **`PROTOCOL_VERSION` Handshake:**
  * On startup (or after STM32 reset / SPI resync), STM32 starts in `SystemState::HandshakePending` (motors disabled, motion commands rejected with `Nack(InvalidState)`).
  * Jetson sends `HandshakeReq(protocolVersion = 1)` on Transfer `0`, then clocks out `HandshakeResp` via `Nop` on Transfer `1` once `DATA_READY` asserts.
  * If either header `version != PROTOCOL_VERSION` or `HandshakeReq.protocolVersion != PROTOCOL_VERSION`, STM32 remains in `HandshakePending` and stages `Nack{ .reason = NackReason::UnsupportedVersion, .rejectedMsgType = rawMsgType, .detail = PROTOCOL_VERSION }`.

### 2.4 Next-Transfer SPI Slave Reply Semantics & `DATA_READY` Timing Diagram
Because the STM32 operates as a hardware DMA SPI Slave, its TX shift register / DMA channel must be armed **before** `CS0` asserts. Consequently, **the reply to Master Transfer $N$ is clocked out during Master Transfer $N+1$**.

* **`DATA_READY` Polarity & Race-Free Arming Rule:**
  * Active-HIGH (`0 V` idle → `3.3 V` STM32 / `1.8 V` Jetson active; monitored via `libgpiod` v1 rising-edge events + level read).
  * **Mandatory Ordering on STM32:** (1) Deassert `DATA_READY = LOW` at CS rising edge / DMA complete before mutating TX buffer; (2) Serialize next reply/async frame into TX DMA buffer and re-arm SPI TX/RX DMA; (3) Issue memory barrier; (4) Assert `DATA_READY = HIGH` if the newly armed frame is anything other than `Idle`.
  * If another frame remains in the Slave async queue behind the currently armed TX frame, Slave sets `FrameFlags::PendingEvent` (`0x02`) in the armed frame's header AND re-asserts `DATA_READY = HIGH` after that frame is clocked out, creating a fresh rising edge for `libgpiod` v1.

```text
Case A: Command -> Immediate Ack -> Asynchronous MotionReady (Stop-and-Go)
==========================================================================
          Transfer N                  Transfer N+1               (Motion + settleMs)     Transfer N+2
     (Master sends MoveTo)      (Master clocks out Ack)                              (Master clocks Event)
CS0  ‾‾\____________________/‾‾‾‾‾\____________________/‾‾‾‾‾‾‾‾‾‾‾‾ ... ‾‾‾‾‾‾‾‾‾‾\____________________/‾‾‾
MOSI ---[ MoveTo (seq=10)  ]-------[   Nop (seq=0)    ]-----------------------------[   Nop (seq=0)    ]----
MISO ---[   Idle (seq=0)   ]-------[Ack(seq=1,ack=10) ]-----------------------------[MotionReady(seq=2)]----
DRDY __________/‾‾‾‾‾‾‾‾‾‾‾‾\__________________________/‾‾‾‾‾‾‾ ... (settle done) /‾‾‾‾‾‾‾‾‾‾\______________
               ^             ^                                                    ^          ^
     DMA armed w/ Ack(10)    Ack clocked out; queue empty ->                     DMA armed   MotionReady
     then DRDY -> HIGH       DMA armed w/ Idle, DRDY -> LOW                      w/ MotionReady clocked out
```

```text
Case B: Simultaneous Collision (Master sends Command while Slave already armed Async Event)
===========================================================================================
          Transfer K (Collision!)              Transfer K+1
     (Master sends SetLed; Slave had     (Master clocks out Ack for SetLed)
      already armed UiEvent + DRDY=1)
CS0  ‾‾‾‾‾\____________________/‾‾‾‾‾‾‾‾‾\____________________/‾‾‾‾‾
MOSI ------[ SetLed (seq=25)  ]-----------[   Nop (seq=0)    ]------
MISO ------[ UiEvent (seq=8)  ]-----------[Ack(seq=9,ack=25) ]------
DRDY ‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾\____/‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾\_______________
                          ^   ^
         UiEvent delivered!   SetLed(25) processed -> Ack(ack=25) armed,
         Zero lost events!    DRDY pulsed LOW->HIGH -> clocked on K+1!
```

### 2.5 Heartbeat Period, Host-Loss Timeout & Clean-Shutdown Handshake
* **Periodic Heartbeat & Host-Loss Motor Stop:**
  * `HEARTBEAT_PERIOD_MS = 100U` (`10 Hz` nominal from Jetson scanner SPI thread). A frame decoded with `DecodeError::None` is structurally valid for liveness, but a valid `Nop` does not refresh the timer; only `Heartbeat` or another valid non-`Nop` Master command/request does.
  * `DEFAULT_HOST_LOSS_TIMEOUT_MS = 500U` (`5×` heartbeat period). If `500 ms` elapses in `Idle`, `Homing`, `Moving`, or `Settling` without a valid `Heartbeat`/non-`Nop` command, STM32 immediately executes a controlled/immediate motor stop, sets `FaultFlags::HostHeartbeatTimeout`, and transitions to `SystemState::Fault`.
* **Clean-Shutdown Sequence (Protecting NVMe Filesystem):**
  1. Operator presses the carrier power button monitored by the always-on STM32G431.
  2. STM32 stops any active motion safely, transitions to `SystemState::ShuttingDown`, stages `ShutdownReq{ .reason = PowerButtonPress, .gracePeriodMs = 15000 }`, and asserts `DATA_READY`.
  3. Jetson receives `ShutdownReq`, notifies connected Desktop Clients (`ShutdownNotice` in M7/M8), flushes `/data` exports, sends `ShutdownAck{ .status = AcceptedSyncingFilesystems, .estimatedPowerOffMs = 5000 }`, and invokes clean OS poweroff (`MOD_SLEEP*` assertion).
  4. STM32 replies `Ack` to `ShutdownAck` and waits for `MOD_SLEEP*` (up to `gracePeriodMs`) before de-asserting power-sequencer enable.

### 2.6 Full Message Catalog & Exact Byte-Level Payload Tables
All payload offsets below are **payload-relative (`0 .. payloadLen - 1`)**; add `FRAME_HEADER_SIZE` (`10`) for absolute frame offsets (`10 .. 61`).

| ID | `MessageType` | Dir | `payloadLen` | Payload Fields (Little-Endian Byte Offsets Within Payload) |
| :-: | :--- | :-: | :-: | :--- |
| `0x01` | `Nop` | M→S | `0 B` | *(empty — clocks out staged Slave frame without eliciting an `Ack`)* |
| `0x02` | `Idle` | S→M | `0 B` | *(empty — Slave default TX filler when queue is empty)* |
| `0x03` | `Ack` | S→M | `2 B` | `[0]` `ackedMsgType` (`u8`), `[1]` `systemState` (`u8` `SystemState`) |
| `0x04` | `Nack` | S→M | `4 B` | `[0]` `reason` (`u8` `NackReason`), `[1]` `rejectedMsgType` (`u8`), `[2..3]` `detail` (`u16` LE) |
| `0x05` | `HandshakeReq` | M→S | `4 B` | `[0]` `protocolVersion` (`u8`), `[1]` `hostCapabilities` (`u8`), `[2]` `sessionFlags` (`u8`), `[3]` `reserved` (`u8 = 0`) |
| `0x06` | `HandshakeResp` | S→M | `12 B` | `[0]` `protocolVersion` (`u8`), `[1]` `capabilities` (`u8`), `[2]` `fwMajor` (`u8`), `[3]` `fwMinor` (`u8`), `[4..5]` `fwPatch` (`u16` LE), `[6]` `systemState` (`u8`), `[7]` `reserved` (`u8 = 0`), `[8..9]` `faultFlags` (`u16` LE), `[10..11]` `heartbeatTimeoutMs` (`u16` LE) |
| `0x07` | `Heartbeat` | M→S | `4 B` | `[0..3]` `hostUptimeMs` (`u32` LE) |
| `0x10` | `HomeAll` | M→S | `4 B` | `[0..1]` `timeoutMs` (`u16` LE; `0` = firmware default), `[2]` `flags` (`u8 = 0`), `[3]` `reserved` (`u8 = 0`) |
| `0x11` | `MoveTo` | M→S | `12 B` | `[0..3]` `turntableMdeg` (`i32` LE, `[-360000, +720000]`), `[4..7]` `tiltMdeg` (`i32` LE, `[-45000, +90000]`), `[8..9]` `settleMs` (`u16` LE, `[0, 10000]`), `[10]` `moveFlags` (`u8 = 0`), `[11]` `reserved` (`u8 = 0`) |
| `0x12` | `SetLed` | M→S | `4 B` | `[0..1]` `pwmPermille` (`u16` LE, `[0, 1000]`), `[2..3]` `reserved` (`u16` LE `= 0`) |
| `0x13` | `EmergencyStop` | M→S | `2 B` | `[0]` `reason` (`u8` `StopReason`), `[1]` `latchSoftwareFault` (`u8`: `0` or `1`) |
| `0x14` | `ClearFaults` | M→S | `2 B` | `[0..1]` `faultMask` (`u16` LE) |
| `0x15` | `GetStatus` | M→S | `0 B` | *(empty — elicits `StatusResp` on next transfer)* |
| `0x20` | `MotionReady` | S→M | `12 B` | `[0..3]` `actualTurntableMdeg` (`i32` LE), `[4..7]` `actualTiltMdeg` (`i32` LE), `[8..9]` `commandSeq` (`u16` LE), `[10]` `motionFlags` (`u8`), `[11]` `reserved` (`u8 = 0`) — **NO `timestamp_us` field** |
| `0x21` | `StatusResp` | S→M | `18 B` | `[0]` `systemState` (`u8`), `[1]` `limitFlags` (`u8`), `[2..3]` `faultFlags` (`u16` LE), `[4..7]` `actualTurntableMdeg` (`i32` LE), `[8..11]` `actualTiltMdeg` (`i32` LE), `[12..13]` `mcuTempDeciC` (`i16` LE, `0.1 °C`), `[14..15]` `ledPwmPermille` (`u16` LE), `[16..17]` `lastMotionSeq` (`u16` LE) |
| `0x30` | `SetUiStatus` | M→S | `48 B` | `[0]` `screenMode` (`u8`), `[1]` `linkFlags` (`u8`), `[2..5]` `usbIpv4` (`u8[4]`), `[6..9]` `lanIpv4` (`u8[4]`), `[10]` `scanProgressPct` (`u8`: `0..100` or `0xFF`), `[11]` `reserved` (`u8 = 0`), `[12..13]` `completedViews` (`u16` LE), `[14..15]` `totalViews` (`u16` LE), `[16..47]` `statusText` (`char[32]` ASCII, NUL-padded) |
| `0x31` | `SetPairingPrompt` | M→S | `42 B` | `[0]` `action` (`u8`: `0 = Dismiss`, `1 = Show`), `[1]` `reserved` (`u8 = 0`), `[2..3]` `pairingRequestId` (`u16` LE), `[4..7]` `clientIpv4` (`u8[4]`), `[8..15]` `verificationCode` (`char[8]` ASCII, NUL-padded), `[16..39]` `clientLabel` (`char[24]` ASCII, NUL-padded), `[40..41]` `timeoutSec` (`u16` LE) |
| `0x32` | `UiEvent` | S→M | `8 B` | `[0]` `eventType` (`u8` `UiEventType`), `[1]` `controlId` (`u8` `UiControlId`), `[2..3]` `rotaryDelta` (`i16` LE), `[4..5]` `pairingRequestId` (`u16` LE), `[6..7]` `reserved` (`u16` LE `= 0`) |
| `0x40` | `ShutdownReq` | S→M | `4 B` | `[0]` `reason` (`u8` `ShutdownReason`), `[1]` `reserved` (`u8 = 0`), `[2..3]` `gracePeriodMs` (`u16` LE) |
| `0x41` | `ShutdownAck` | M→S | `4 B` | `[0]` `status` (`u8` `ShutdownAckStatus`), `[1]` `reserved` (`u8 = 0`), `[2..3]` `estimatedPowerOffMs` (`u16` LE) |

### 2.7 Concrete Header Architecture & C++20 Signatures
Remove `src/firmware/shared/protocol/include/protocol_placeholder.hpp` and create modular, single-responsibility headers under `src/firmware/shared/protocol/include/svx/firmware/protocol/` complying strictly with `.clang-tidy` (`custom-brace-initialization`, `modernize-use-designated-initializers`, `CamelCase` types/enums, `camelBack` functions/fields, `UPPER_CASE` global constants, `m_` private members):

* `include/svx/firmware/protocol/wire.hpp` — Pure `constexpr` little-endian readers/writers (`readU16`, `readU32`, `readI16`, `readI32`, `writeU16`, `writeU32`, `writeI16`, `writeI32`) operating on `std::span<const std::uint8_t>` / `std::span<std::uint8_t>` via unsigned shifts and masks (zero UB, zero unaligned pointer casts, zero `-Wconversion` warnings).
* `include/svx/firmware/protocol/crc16.hpp` — `constexpr` 256-entry `CRC16_CCITT_TABLE` generator and `crc16Ccitt(std::span<const std::uint8_t> data) noexcept`, plus `static_assert` verifying `crc16Ccitt("123456789") == 0x29B1U` at compile time.
* `include/svx/firmware/protocol/types.hpp` — Wire constants (`PROTOCOL_VERSION`, `FRAME_MTU`, `FRAME_HEADER_SIZE`, `FRAME_CRC_SIZE`, `MAX_PAYLOAD_SIZE`, `FRAME_MAGIC`, `HEARTBEAT_PERIOD_MS`, `DEFAULT_HOST_LOSS_TIMEOUT_MS`), `FrameBuffer = std::array<std::uint8_t, FRAME_MTU>`, `FrameHeader`, `MessageType`, `FrameDirection`, `FrameFlags`, `NackReason`, `SystemState`, `FaultFlags`, `LimitFlags`, `UiScreenMode`, `PcLinkFlags`, `PairingPromptAction`, `UiEventType`, `UiControlId`, `ShutdownReason`, `ShutdownAckStatus`, `EncodeError`, `DecodeError`, and `constexpr expectedPayloadLength(MessageType)`.
* `include/svx/firmware/protocol/messages.hpp` — Strongly typed POD-like C++20 value structs (`NopMsg`, `IdleMsg`, `AckMsg`, `NackMsg`, `HandshakeReqMsg`, `HandshakeRespMsg`, `HeartbeatMsg`, `HomeAllMsg`, `MoveToMsg`, `SetLedMsg`, `EmergencyStopMsg`, `ClearFaultsMsg`, `GetStatusMsg`, `MotionReadyMsg`, `StatusRespMsg`, `SetUiStatusMsg`, `SetPairingPromptMsg`, `UiEventMsg`, `ShutdownReqMsg`, `ShutdownAckMsg`), each with `WIRE_SIZE` constant, `operator==`, and explicit `encodePayload` / `decodePayload` methods. Also provides a zero-heap tagged union / `DecodedMessage` (avoiding `std::variant` `std::bad_variant_access` exception machinery under `-fno-exceptions` if any library path touches throwing accessors—either a small custom discriminated union or `std::get_if`-only wrapper verified under ARM `-fno-exceptions -fno-rtti`!).
* `include/svx/firmware/protocol/codec.hpp` — Frame-level `encodeFrame(...)` and `decodeFrame(...)` functions:
  ```cpp
  namespace svx::firmware::protocol
  {
      struct EncodeResult final
      {
          EncodeError error{ EncodeError::None };
          std::size_t bytesWritten{ 0U };
      };

      struct DecodeResult final
      {
          DecodeError error{ DecodeError::None };
          FrameHeader header{};
          DecodedMessage message{};
          std::uint16_t rawSeq{ 0U };
          std::uint8_t rawMsgType{ 0U };
      };

      template <typename TMessage>
      [[nodiscard]] constexpr EncodeResult encodeFrame(
          const FrameHeader& header,
          const TMessage& payload,
          std::span<std::uint8_t> outFrame) noexcept;

      [[nodiscard]] constexpr EncodeResult encodeFrameRaw(
          const FrameHeader& header,
          std::span<const std::uint8_t> payloadBytes,
          std::uint8_t* outData,
          std::size_t outLen) noexcept;

      [[nodiscard]] constexpr DecodeResult decodeFrame(
          std::span<const std::uint8_t> inFrame,
          FrameDirection expectedDirection) noexcept;

      [[nodiscard]] constexpr DecodeResult decodeFrameRaw(
          const std::uint8_t* inData,
          std::size_t inLen,
          FrameDirection expectedDirection) noexcept;

      [[nodiscard]] constexpr std::optional<NackReason> toNackReason(DecodeError error) noexcept;
  } // namespace svx::firmware::protocol
  ```
* `include/svx/firmware/protocol/SlaveStaging.hpp` — Zero-heap `SlaveChannel<std::size_t AsyncQueueCapacity = 4U>` state machine modeling exact next-transfer SPI Slave TX staging:
  * Pre-populates `Idle` at construction (`dataReady() == false`).
  * `enqueueAsync(const TMessage& msg)` encodes an asynchronous Slave event (`MotionReady`, `UiEvent`, `ShutdownReq`, or unsolicited `StatusResp`) into a fixed static ring buffer; if `Idle` is currently armed, promotes it immediately into the active TX slot and sets `dataReady() == true`.
  * `stageCommandReply(std::uint16_t ackSeq, const TMessage& reply)` stages the immediate reply to the Master's command (`HandshakeResp`, `StatusResp`, `Ack`, `Nack`) so it takes precedence on transfer `N+1` while preserving any queued async events behind it (`FrameFlags::PendingEvent`). It accepts only the non-zero sequence of the currently awaiting command when no reply is already pending; the `m_awaitingReply` gate blocks async events until this matching reply is staged.
  * `onTransferComplete(std::span<const std::uint8_t, FRAME_MTU> mosiRx, FrameBuffer& clockedOutMiso)` atomically captures the `MISO` frame that was just clocked out on transfer `N`, decodes `mosiRx` according to the `DecodeError` → `NackReason` mapping (including deterministic uncorrelated `BadCrc`; `BadMagic` is ignored without Nack), advances the next staged TX frame + `PendingEvent` flag, and updates `dataReady()`. Duplicate command sequences return `DuplicateSeq` and are never re-executed, including duplicates received before reply staging; once available, the cached reply is replayed into the next transfer.
* `include/svx/firmware/protocol/protocol.hpp` — Single umbrella header including all six headers above.

---

## 3. Ordered Step-by-Step Implementation Breakdown

### Step 1: Author `docs/protocol_spec.md` (Bit/Byte Wire Contract & Timing Diagrams)

#### Objective & Rationale
Write the human- and agent-readable byte-level specification first (contract-first discipline) so every constant, field offset, CRC parameter, error code, and state diagram is explicitly fixed before code and golden byte vectors are written.

#### Files / Artifacts to Create or Update
* `docs/protocol_spec.md` (new)

#### Key Technical Details & Constraints
1. Document physical/link assumptions: `SPI0` Mode 0 (`CPOL=0, CPHA=0`), MSB-first bit order, `FRAME_MTU = 64` B CS-framed DMA transfers, no COBS, `TXU0304` (3+1) + 1-channel unidirectional 1.8 V ↔ 3.3 V level shifting, and `DATA_READY` active-HIGH edge/level semantics for `libgpiod` v1.
2. Document the exact 64-byte frame layout table (`magic = 0x5853`, `version = 1`, `msgType`, `flags`, `payloadLen`, `seq`, `ackSeq`, `payload[52]`, `crc16`), little-endian multi-byte encoding rules, and deterministic zero-padding `[10 + payloadLen .. 61]`.
3. Specify **CRC-16/CCITT-FALSE** (`poly = 0x1021`, `init = 0xFFFF`, `refin = false`, `refout = false`, `xorout = 0x0000`, `"123456789"` → `0x29B1`, wire storage `[62] = LSB, [63] = MSB`) and the strict 14-step direction-aware `decodeFrame()` validation precedence (including `UnexpectedAckSeq` and `WrongDirection`).
4. Provide ASCII timing diagrams for: (a) `HandshakeReq` → `HandshakeResp` and version-mismatch → `Nack(UnsupportedVersion)`; (b) normal command → next-transfer `Ack` → async `MotionReady` after `settleMs` (explicitly noting **no** `timestamp_us` and Jetson `MotionReady + 1 exposure` frame discard); (c) simultaneous Master command + Slave async event collision (`Case B`); (d) CRC/framing fault → `Nack` + resync; (e) `100 ms` `Heartbeat` & `500 ms` host-loss motor stop; and (f) power-button `ShutdownReq` → `ShutdownAck` → `Ack` → `MOD_SLEEP*` sequence.
5. Tabulate all 20 messages, every enum (`MessageType`, `FrameFlags`, `NackReason`, `SystemState`, `FaultFlags`, `LimitFlags`, UI & shutdown enums), valid parameter ranges, and at least 3 worked hexadecimal wire-frame examples.

#### Verification Command(s) / Done Criteria
* Every offset, size, enum numeric value, and CRC parameter in `docs/protocol_spec.md` is cross-checked against §2 of this plan with zero ambiguity.

---

### Step 2: Implement Core Header-Only Primitives (`wire.hpp`, `crc16.hpp`, `types.hpp`)

#### Objective & Rationale
Build the allocation-free, `constexpr`-capable foundational building blocks (explicit LE byte serialization, CRC-16/CCITT-FALSE, wire constants, and enums) with compile-time `static_assert` self-tests.

#### Files / Artifacts to Create or Update
* `src/firmware/shared/protocol/include/svx/firmware/protocol/wire.hpp`
* `src/firmware/shared/protocol/include/svx/firmware/protocol/crc16.hpp`
* `src/firmware/shared/protocol/include/svx/firmware/protocol/types.hpp`

#### Key Technical Details & Constraints
1. **Strict Compiler & `.clang-tidy` Cleanliness:**
   * Every variable and member uses brace initialization (`std::uint16_t crc{ 0xFFFFU };`) to pass `custom-brace-initialization`.
   * Explicit `static_cast<std::uint8_t>(...)` / `static_cast<std::uint16_t>(...)` on arithmetic expressions where integer promotion to `int` occurs, ensuring zero `-Wconversion` warnings on both GCC 11 (x86_64) and `arm-none-eabi-g++` (32-bit Cortex-M4F).
   * Signed integer decoding (`readLeI16`, `readLeI32`) reconstructs the unsigned pattern (`std::uint16_t` / `std::uint32_t`) first and converts via `static_cast<std::int16_t>` / `static_cast<std::int32_t>` (well-defined two's-complement conversion in C++20; zero signed left-shift UB).
2. **Compile-Time Assertions:**
   * `static_assert(FRAME_HEADER_SIZE + MAX_PAYLOAD_SIZE + FRAME_CRC_SIZE == FRAME_MTU);`
   * `static_assert(FRAME_MTU == 64U && FRAME_HEADER_SIZE == 10U && MAX_PAYLOAD_SIZE == 52U && FRAME_CRC_SIZE == 2U);`
   * `static_assert(crc16Ccitt(std::array<std::uint8_t, 9>{ '1','2','3','4','5','6','7','8','9' }) == 0x29B1U);`

#### Verification Command(s) / Done Criteria
* Headers compile standalone as `constexpr` expressions with zero warnings.

---

### Step 3: Implement Message Payloads, Wire Codec & `static_assert` Verification (`messages.hpp`, `codec.hpp`)

#### Objective & Rationale
Implement all 20 strongly typed message structs, explicit byte-by-byte payload encoders/decoders, discriminated `DecodedMessage` container (safe under `-fno-exceptions -fno-rtti`), and the 64-byte frame encoder/decoder enforcing all wire invariants.

#### Files / Artifacts to Create or Update
* `src/firmware/shared/protocol/include/svx/firmware/protocol/messages.hpp`
* `src/firmware/shared/protocol/include/svx/firmware/protocol/codec.hpp`

#### Key Technical Details & Constraints
1. **Zero Packed-Struct Casts:** Never use `__attribute__((packed))`, `#pragma pack`, or `reinterpret_cast<const Foo*>(buf)`. Every field is serialized/deserialized at its exact `OFFSET_*` constant using `wire.hpp` helpers and `std::copy_n` / loop copy for fixed `std::array<std::uint8_t, 4>` IPv4 octets and `std::array<char, N>` ASCII buffers.
2. **Compile-Time Offset & Size `static_assert`s:**
   * Define named `OFFSET_*` constants and `WIRE_SIZE` on every message struct and `static_assert` that the last field's `OFFSET + FIELD_SIZE == WIRE_SIZE`, `WIRE_SIZE <= MAX_PAYLOAD_SIZE`, and `expectedPayloadLength(MessageType::X) == XMsg::WIRE_SIZE` for all 20 message types.
   * Explicitly verify via `static_assert` that `MotionReadyMsg` has `WIRE_SIZE == 12U` (`actualTurntableMdeg`, `actualTiltMdeg`, `commandSeq`, `motionFlags`, `reserved`) and no timestamp member.
3. **Range & Reserved-Byte Validation on Decode:**
   * Reject out-of-range angle bounds on `MoveToMsg` (`turntableMdeg` outside `[-360000, +720000]`, `tiltMdeg` outside `[-45000, +90000]`, `settleMs > 10000`), `SetLedMsg` (`pwmPermille > 1000`), invalid enum values (e.g., `PairingPromptAction > 1`, invalid `SystemState`/`UiScreenMode`), non-zero reserved payload fields, and non-NUL bytes trailing the first `'\0'` in fixed ASCII strings (or enforce clean ASCII/NUL padding rules documented in `docs/protocol_spec.md`).
4. **Exception-Free Tagged Union (`DecodedMessage`):**
   * Use an explicit `union` of trivially copyable message structs paired with `MessageType type{ MessageType::Idle }` (or a non-throwing accessor API `as<MoveToMsg>()` returning `const MoveToMsg*`) so zero `__cxa_throw*` or exception-handling symbols can ever be pulled into `svx_firmware_motion.elf`.

#### Verification Command(s) / Done Criteria
* `constexpr` round-trip `static_assert` check compiles cleanly under `-std=c++20 -fno-exceptions -fno-rtti`.

---

### Step 4: Implement Next-Transfer Slave Staging Helper, Umbrella Header & CMake Update

#### Objective & Rationale
Provide the reusable zero-heap next-transfer SPI Slave staging state machine (`SlaveChannel`), expose the clean `protocol.hpp` umbrella header, and update `src/firmware/shared/protocol/CMakeLists.txt` to export the finalized header set and remove `protocol_placeholder.hpp`.

#### Files / Artifacts to Create or Update
* `src/firmware/shared/protocol/include/svx/firmware/protocol/SlaveStaging.hpp`
* `src/firmware/shared/protocol/include/svx/firmware/protocol/protocol.hpp`
* `src/firmware/shared/protocol/CMakeLists.txt`
* Delete `src/firmware/shared/protocol/include/protocol_placeholder.hpp`

#### Key Technical Details & Constraints
1. **`SlaveChannel<AsyncQueueCapacity>` Semantics:**
   * Fixed-capacity SPSC/single-threaded ring buffer of pre-encoded `FrameBuffer` entries (`0 B` heap).
   * Enforces **next-transfer causality**: `currentTxFrame()` returns the 64-byte frame armed *before* CS falls; `onTransferComplete(rxSpan, outClockedMiso)` copies out the `MISO` frame that was clocked during transfer `N` and only *then* decodes `rxSpan` to arm the reply for transfer `N+1`.
   * Automatically stages mapped `Nack` responses for trusted decode errors, plus an uncorrelated `Nack(BadCrc)` for CRC failure; ignores `BadMagic` without Nack. It sets `ackSeq = decodeResult.rawSeq` and `flags = FrameFlags::AckValid` only when the raw sequence is trusted.
   * `enqueueAsync` accepts `MotionReady`, `UiEvent`, `ShutdownReq`, and unsolicited `StatusResp` fault/limit/abort reports.
   * Ignores `Nop` (does not generate `Ack`; pops next queued async frame or falls back to `Idle` with `dataReady() == false`).
   * Sets `FrameFlags::PendingEvent` on an outgoing frame whenever ≥ 1 additional async event remains queued behind it, recomputing CRC cleanly.
2. **CMake Formatting & Target Sources:**
   * List all 7 headers in `target_sources(svx_firmware_protocol INTERFACE ...)` in `src/firmware/shared/protocol/CMakeLists.txt`, formatted cleanly per `.cmake-format.json`.

#### Verification Command(s) / Done Criteria
```bash
./scripts/devcontainer.sh run ./scripts/format.sh --check -- src/firmware/shared/protocol/CMakeLists.txt
```

---

### Step 5: Cross-Domain Consumer Integration (`motion-stm32-*`, `motion-desktop-*`, `scanner-desktop-*`)

#### Objective & Rationale
Guarantee that `svx::firmware::protocol` headers are actively compiled and linted in **both** the 32-bit ARM Cortex-M4F firmware target (`motion-stm32-debug` / `motion-stm32-release`) and the 64-bit host targets (`motion-desktop-*` and `scanner-desktop-*`). Because `svx::firmware::protocol` is an `INTERFACE` library, its headers are only compiled by `arm-none-eabi-g++` and analyzed by `run_clang_tidy.py --arm-only` if at least one translation unit in `svx_motion_app` includes `<svx/firmware/protocol/protocol.hpp>`.

#### Files / Artifacts to Create or Update
* `src/firmware/motion/CMakeLists.txt` (link `svx::firmware::protocol` `PUBLIC` on `svx_motion_app`)
* `src/firmware/motion/app/protocol_contract_check.cpp`: compile-time `static_assert`s covering frame dimensions, `MotionReady`, `SlaveChannel` size/trivial-copyability, and the CRC check vector, plus only a minimal stack-safe runtime symbol.
* `src/firmware/scanner/scanner_smoke.cpp` (include `<svx/firmware/protocol/protocol.hpp>` and verify `PROTOCOL_VERSION` / `FRAME_MTU` integration alongside `cuda_core_api.h`)

#### Key Technical Details & Constraints
1. **Domain Boundary Preservation (`src/firmware/motion/app/`):** `svx_motion_app` is explicitly the home of the platform-independent protocol parser (`docs/PROJECT_SPEC.md` §3 Domain A). Including `<svx/firmware/protocol/protocol.hpp>` in `src/firmware/motion/app/` introduces zero HAL, OSAL, FreeRTOS, POSIX, or simulation dependencies and keeps `scripts/check_boundaries.sh` 100% clean.
2. **Zero-Heap & Flash/RAM Gate:** Verify via `scripts/verify_stm32_elf.py` that `svx_firmware_motion.elf` in both `motion-stm32-debug` and `motion-stm32-release` contains zero forbidden symbols (`malloc`, `free`, `_sbrk`, `_Znwj`, `__cxa_guard_acquire`, `__cxa_atexit`, etc.) and stays well within 128 KiB Flash / 32 KiB static RAM.

#### Verification Command(s) / Done Criteria
```bash
./scripts/devcontainer.sh run ./scripts/build_presets.sh --no-test motion-stm32-debug motion-stm32-release
./scripts/devcontainer.sh run ./scripts/verify_stm32_elf.py motion-stm32-debug motion-stm32-release
```

---

### Step 6: Comprehensive GoogleTest & Fuzz Suite (`src/firmware/shared/protocol/tests/`)

#### Objective & Rationale
Replace `test_protocol_smoke.cpp` with a thorough, deterministic GoogleTest suite executed under **both** `motion-desktop-{debug,release}` and `scanner-desktop-{debug,release}` that proves every Milestone 2 exit criterion in `docs/PROJECT_SPEC.md` §7.

#### Files / Artifacts to Create or Update
* `src/firmware/shared/protocol/tests/CMakeLists.txt`
* `src/firmware/shared/protocol/tests/test_protocol_comprehensive.cpp`
* `src/firmware/shared/protocol/tests/test_protocol_smoke.cpp`

#### Key Technical Details & Constraints
1. **`test_protocol_comprehensive.cpp` CRC and framing coverage:**
   * Standard check vector `"123456789"` → `0x29B1`; empty span → `0xFFFF`; single-byte `0x00` and `0xFF` vectors.
   * **Exhaustive single-bit-flip detection:** For every one of the 20 message types, encode a valid 64-byte frame, flip each of the $64 \times 8 = 512$ bits individually (`10,240` mutated frames), and assert 100% are rejected (`BadCrc` or `BadMagic` when bit flip lands in `[0..1]`).
   * Double-bit-flip and 16-bit burst-error rejection tests across header, payload, padding, and CRC bytes.
2. **`test_protocol_comprehensive.cpp` golden-vector coverage:**
   * **Exact byte-by-byte little-endian golden wire verification** for all 20 `MessageType`s (`Nop`, `Idle`, `Ack`, `Nack`, `HandshakeReq`, `HandshakeResp`, `Heartbeat`, `HomeAll`, `MoveTo` including negative millidegree angles, `SetLed`, `EmergencyStop`, `ClearFaults`, `GetStatus`, `MotionReady`, `StatusResp` including negative `mcuTempDeciC`, `SetUiStatus` with `192.168.55.1` + LAN IPv4 + progress, `SetPairingPrompt` with LAN IPv4 + code + client label, `UiEvent` with negative `rotaryDelta` + `pairingRequestId`, `ShutdownReq`, `ShutdownAck`).
   * Round-trip encode → decode equality + boundary value tests (min/max `turntableMdeg` `[-360000, +720000]`, min/max `tiltMdeg` `[-45000, +90000]`, `settleMs = 0` and `10000`, `pwmPermille = 0` and `1000`, zero-length payloads, max-length `SetUiStatus` 48 B payload, full 32-char / 24-char ASCII strings without NUL vs NUL-padded).
   * Compile-time / runtime assertions confirming sizes and byte offsets match `docs/protocol_spec.md` tables.
3. **`test_protocol_comprehensive.cpp` validation and fuzz coverage:**
   * **Negative & malformed buffer tests:** `decodeFrameRaw(nullptr, 64)` → `NullBuffer`; `encodeFrameRaw(..., nullptr, 64)` → `NullBuffer`; truncated spans (`0, 1, 9, 10, 63` bytes) → `TruncatedFrame`; oversized spans (`65, 128, 4096` bytes) → `OversizedFrame`.
   * **Dead/floating bus rejection:** All-`0x00` (64 bytes) → `BadMagic`; all-`0xFF` (64 bytes) → `BadMagic`.
   * **Header/payload corruption:** Valid CRC recomputed over frames with wrong `version` (`0`, `2`, `255`) → `UnsupportedVersion` (preserving `rawSeq` and `rawMsgType`); unknown `msgType` (`0x00`, `0x7F`, `0xFF`) → `UnknownMsgType`; wrong `payloadLen` for known `msgType` or `payloadLen > 52` → `InvalidPayloadLength`; reserved `flags` bit set → `InvalidFlags`; non-zero byte in padding `[10 + payloadLen .. 61]` (even with recomputed valid CRC!) → `NonZeroPadding`; out-of-range parameter (`pwmPermille = 1001`, `settleMs = 10001`, non-zero reserved payload byte) → `InvalidPayloadValue`.
   * **Sequence rollover:** Encode/decode across `0xFFFE` → `0xFFFF` → `0x0001` for both `seq` and `ackSeq`, explicitly skipping reserved zero.
   * **≥ $10^6$-iteration deterministic random fuzz test:** Seeded `SplitMix64` / `XorShift64*` PRNG (`seed = 0x534F4C564F583032ULL`) generating:
     * `500,000` uniformly random 64-byte frames + random-length (`0..128` B) buffers; and
     * `500,000` structured mutations of valid frames (random 1..8 byte corruptions with and without recomputed `magic`/header fields).
     * Asserts **zero crashes/UB** and **zero frames ever accepted whose recomputed CRC-16 over `[0..61]` mismatches `[62..63]`** (completes in `< 1.5 s` in Debug, `< 0.3 s` in Release).
4. **`test_protocol_comprehensive.cpp` next-transfer staging coverage:**
   * Simulates full-duplex SPI CS transfers (`Transfer 0 .. N`):
     * Transfer `0`: Master sends `HandshakeReq(seq=1)` → receives initial `Idle`; `DATA_READY` transitions `false -> true`.
     * Transfer `1`: Master sends `Nop(seq=0)` → receives `HandshakeResp(ackSeq=1, flags=AckValid)`; `DATA_READY` transitions `true -> false`.
     * Version mismatch test: Master sends `HandshakeReq(seq=s, header version = 2, valid CRC)` on Transfer `k` → receives `Nack(reason=UnsupportedVersion, detail=1)` with `ackSeq = s` on Transfer `k+1`.
     * Async event + collision test (`Case B`): Slave queues `MotionReady` (`DATA_READY == true`); Master simultaneously sends `SetLed(seq=50)` instead of `Nop` → Master receives `MotionReady` on that transfer, `DATA_READY` stays/re-asserts `true`, and Master receives `Ack(ackSeq=50)` on the next `Nop` transfer!
     * Multi-event backlog (`PendingEvent` flag): Slave queues `UiEvent` + `ShutdownReq` → first `Nop` clocks out `UiEvent` with `FrameFlags::PendingEvent` set and `DATA_READY == true`; second `Nop` clocks out `ShutdownReq` with `PendingEvent` cleared and `DATA_READY == false`.

#### Verification Command(s) / Done Criteria
```bash
./scripts/devcontainer.sh run ./scripts/build_presets.sh --test motion-desktop-debug motion-desktop-release
./scripts/devcontainer.sh run ./scripts/build_presets.sh --test scanner-desktop-debug scanner-desktop-release
```

---

### Step 7: Full DevContainer Gate Sweep, `clang-tidy`, Zero-Heap Verification & Spec Sync

#### Objective & Rationale
Run the complete CI gate sequence inside `solvox-devcontainer:m1` exactly as `.github/workflows/ci.yml` executes it, update `docs/PROJECT_SPEC.md` §8.4, and prepare the PR targeting `develop`.

#### Files / Artifacts to Create or Update
* `docs/PROJECT_SPEC.md` (§8.4 Architecture Change Log entry)

#### Verification Command(s) / Done Criteria
```bash
./scripts/devcontainer.sh run ./scripts/check_toolchain.sh --assert-no-qt
./scripts/devcontainer.sh run ./scripts/format.sh --check
./scripts/devcontainer.sh run ./scripts/check_boundaries.sh
./scripts/devcontainer.sh run ./scripts/build_presets.sh --no-test tools
./scripts/devcontainer.sh run ./scripts/build_presets.sh --no-test motion-stm32-debug motion-stm32-release
./scripts/devcontainer.sh run ./scripts/verify_stm32_elf.py motion-stm32-debug motion-stm32-release
./scripts/devcontainer.sh run ./scripts/build_presets.sh --test motion-desktop-debug motion-desktop-release
./scripts/devcontainer.sh run ./scripts/build_presets.sh --test scanner-desktop-debug scanner-desktop-release
./scripts/devcontainer.sh run ./scripts/build_presets.sh --test client-debug client-release
./scripts/devcontainer.sh run ./scripts/build_presets.sh --test simulation-debug simulation-release
./scripts/devcontainer.sh run ./scripts/run_clang_tidy.py --host-only
./scripts/devcontainer.sh run ./scripts/run_clang_tidy.py --arm-only
```
* **Done Criteria:** Every command exits `0` with zero warnings, zero formatting diffs, zero boundary leaks, zero STM32 heap symbols, and 100% passing `ctest` suites.

---

## 4. Dependency & Parallelization Map

### 4.1 Execution Graph

```text
  [Step 1: docs/protocol_spec.md — Lock 64B Wire Layout, CRC-16, Timing & 20 Messages]
                                           |
                                           v
  [Step 2: Core Primitives — wire.hpp, crc16.hpp, types.hpp + constexpr static_asserts]
                                           |
                                           v
  [Step 3: Message Structs & Frame Codec — messages.hpp, codec.hpp (Zero-Cast LE)]
                                           |
                                           v
  [Step 4: Next-Transfer SlaveChannel, protocol.hpp Umbrella & CMakeLists Update]
                         /                                   \
                        v                                     v
  [Step 5: Cross-Domain Consumer Checks          [Step 6: GoogleTest & 10^6 Fuzz Suite
   in motion/app & scanner + STM32 ELF Gate]      (CRC, Golden Bytes, Rollover, Slave)]
                         \                                   /
                          \                                 /
                           v                               v
  [Step 7: Full DevContainer Sweep (format, boundaries, clang-tidy host+ARM) + §8.4 Sync]
                                           |
                                           v
                        [Milestone 2 Complete on `develop`]
```

### 4.2 Sequential vs. Parallel Scheduling Rules

| Workstream / Step | Prerequisites | Parallelizable With | Recommended PR Slicing (`develop`) |
| :--- | :--- | :--- | :--- |
| **Step 1** (`docs/protocol_spec.md`) | None (M1 complete) | **Milestone 3** (`desktop_api_spec.md` / `svx::api::client`) & **Milestone 5** (`cuda_core_api.h`) | Contract-first; must stabilize before Steps 3–6 |
| **Steps 2–4** (`svx::firmware::protocol` headers + CMake) | Step 1 | Independent of `src/shared/api/client/` and `cuda_core/` | Single-writer contract implementation (`feature/m2-spi-protocol`) |
| **Step 5** (`motion` & `scanner` compile consumers) | Step 4 | **Step 6** (disjoint files: `motion/app` + `scanner` vs `protocol/tests`) | Included in same PR as Steps 2–4 so CI compiles STM32 + host together |
| **Step 6** (`src/firmware/shared/protocol/tests/*`) | Step 4 | **Step 5** (`Software Tester` can author tests in parallel with consumer wiring) | Included in same PR (or immediate test PR before milestone close) |
| **Step 7** (Full verification & `PROJECT_SPEC.md` §8.4) | Steps 1–6 | — | Final gate before merging PR into `develop` |

---

## 5. Exit Criteria Traceability Matrix

A milestone closes only when **every** exit criterion from `docs/PROJECT_SPEC.md` §7 (Milestone 2) is proven by a named CI step or `ctest` target in the closing PR.

| # | Milestone 2 Exit Criterion (`docs/PROJECT_SPEC.md` §7) | Implementing Step(s) | Automated Test / Gate | Required Evidence in Closing PR |
| :-: | :--- | :--- | :--- | :--- |
| **1** | `docs/protocol_spec.md` covers fixed frame size/MTU, byte offsets, exact CRC-16-CCITT parameters + check value, `seq`/`ACK`/`NACK`/error codes, next-transfer `DATA_READY` timing diagram, `PROTOCOL_VERSION` handshake + mismatch behavior, heartbeat & host-loss timeout, full §4.1 message catalog (incl. UI/OLED IPv4 status & LAN pairing prompt, no `timestamp_us` on `MOTION_READY`), and clean-shutdown sequence. | **Step 1** | Spec-to-header `static_assert` parity + PR review checklist | Committed `docs/protocol_spec.md` matching all `OFFSET_*` / `WIRE_SIZE` constants in `types.hpp` & `messages.hpp`. |
| **2** | Round-trip of every message type in `motion-desktop-debug` (plus golden wire-byte LE verification and boundary values). | **Steps 3, 6** | `FirmwareProtocolComprehensive.AllTwentyMessageTypesRoundTrip` and `GoldenWireVectors` in `test_protocol_comprehensive.cpp` | Green `ctest` log showing all 20 message golden-vector & round-trip tests passing. |
| **3** | CRC-16-CCITT check-value test (`"123456789"` → `0x29B1`) and exhaustive single-bit-flip detection. | **Steps 2, 6** | `crc16.hpp` static assertions plus `FirmwareProtocolComprehensive.*` in `test_protocol_comprehensive.cpp` (all 512 bit positions × 20 message types = 10,240 flips) | Green `ctest` log for `FirmwareProtocolComprehensive.Crc16CcittFalseCheckValues` and `AllTwentyMessageTypesRejectAllSingleBitMutations`. |
| **4** | ≥ $10^6$-iteration random fuzz that never crashes and never accepts a CRC-mismatched frame. | **Steps 3, 6** | `FirmwareProtocolComprehensive.DeterministicMutationFuzz` in `test_protocol_comprehensive.cpp` | Green `ctest` log in `motion-desktop-{debug,release}` & `scanner-desktop-{debug,release}` with runtime reported. |
| **5** | Rejection of corrupted, truncated, oversized, `nullptr`, non-zero-padded, all-`0x00`, and all-`0xFF` frames. | **Steps 3, 6** | `FirmwareProtocolComprehensive.DirectionAwareMalformedFrames` in `test_protocol_comprehensive.cpp` | Green `ctest` log covering `NullBuffer`, `TruncatedFrame`, `OversizedFrame`, `BadMagic`, `BadCrc`, `InvalidFlags`, `InvalidPayloadLength`, `UnknownMsgType`, `NonZeroPadding`, and `InvalidPayloadValue`. |
| **6** | Sequence rollover (`0xFFFE` → `0xFFFF` → `0x0001`, skipping reserved zero). | **Steps 3, 4, 6** | `FirmwareProtocolComprehensive.SlaveFullSequenceWrapCheck` and related round-trip tests | Green `ctest` log verifying protocol sequence rollover for `seq` and `ackSeq`. |
| **7** | Next-transfer SPI slave reply model (reply to transfer $n$ clocked out on $n+1$, `DATA_READY` staging, and async collision safety). | **Steps 4, 6** | `FirmwareProtocolComprehensive.Slave*` tests in `test_protocol_comprehensive.cpp` | Green `ctest` log proving transfer $n \to n+1$ causality, duplicate suppression/replay, `Nop` non-`Ack` rule, `PendingEvent` chaining, and simultaneous command+event delivery. |
| **8** | Version mismatch → `NACK` (`NackReason::UnsupportedVersion`). | **Steps 3, 4, 6** | `FirmwareProtocolComprehensive.SlaveAutomaticNackBadCrcAndUnknownType` and codec validation tests | Green `ctest` log verifying both header `version != 1` (with valid CRC) and `HandshakeReq` version mismatch stage `Nack(UnsupportedVersion)` on transfer $n+1$. |
| **9** | Headers compile in a `motion-stm32-debug` (and `release`) TU under full §3 `-Werror` flags; ELF has 0 heap symbols (`nm`); `static_assert`ed sizes/offsets match `protocol_spec.md`; 0 `clang-tidy` warnings (`custom-style.so`) and clean format/boundary gates. | **Steps 2–5, 7** | `build_presets.sh`, `verify_stm32_elf.py`, `format.sh --check`, `check_boundaries.sh`, `run_clang_tidy.py --host-only` & `--arm-only` | Green `ci.yml` PR run showing STM32 Flash/SRAM printout, `0` forbidden symbols, and `0` host + ARM `clang-tidy` warnings. |

---

## 6. Open Risks, Assumptions & Mitigations

1. **Integer Promotion & `-Wconversion` Differences Between 64-Bit x86_64 and 32-Bit ARM Cortex-M4F:**
   * *Risk:* Bitwise shifts on `std::uint8_t` / `std::uint16_t` promote to 32-bit signed `int` in C++, and `std::size_t` is 64-bit on x86_64 (`motion-desktop-*`, `scanner-desktop-*`) but 32-bit on Cortex-M4F (`motion-stm32-*`), which can trigger `-Wconversion -Werror` or `clang-tidy` narrowing diagnostics on only one target.
   * *Mitigation:* Perform explicit narrow casts (`static_cast<std::uint8_t>((value >> 8U) & 0xFFU)`) in `wire.hpp`/`crc16.hpp`, compile `<svx/firmware/protocol/protocol.hpp>` inside `src/firmware/motion/app/` (Step 5), and run **both** `run_clang_tidy.py --host-only` and `run_clang_tidy.py --arm-only`.
2. **`std::variant` Exception / RTTI / Code-Bloat Hazards Under `-fno-exceptions -fno-rtti`:**
   * *Risk:* Accidental use of `std::get<T>` or `std::visit` on certain Newlib/libstdc++ configurations can reference `__throw_bad_variant_access` or inflate Cortex-M4F `.text` tables across 20 alternatives.
   * *Mitigation:* Implement `DecodedMessage` in `messages.hpp` as an explicit, trivially copyable tagged `union` with safe pointer-returning `as<T>()` accessors (`nullptr` on tag mismatch), guaranteeing zero exception symbols (`scripts/verify_stm32_elf.py`) and minimal ARM code size.
3. **Debug-Mode Runtime of the $10^6$-Iteration Fuzz Test in CI:**
   * *Risk:* At `-O0` (`motion-desktop-debug` and `scanner-desktop-debug`), a naive byte-by-byte bitwise CRC over `1,000,000 × 64` bytes (`512,000,000` inner loop iterations) could take 5–10 seconds per preset.
   * *Mitigation:* Using the 256-entry `constexpr` lookup table in `crc16.hpp` (`62` array lookups per frame, zero heap allocations, stack-reused `FrameBuffer`) reduces `1,000,000` decode iterations to `~6.2 × 10^7` table lookups, executing in `< 0.5–1.2 s` even at `-O0` and `< 0.15 s` in Release.
4. **Simultaneous Master Command + Slave Async Event Race on Full-Duplex SPI:**
   * *Risk:* If the Jetson initiates a command transfer (`MoveTo` / `Heartbeat`) at the same instant the STM32 has already armed an asynchronous event (`MotionReady` / `UiEvent` / `ShutdownReq`) in its TX DMA buffer, a naive Slave implementation could either overwrite the outgoing TX buffer mid-CS or drop the command reply.
   * *Mitigation:* Lock down the `Case B` rule in `docs/protocol_spec.md` and `SlaveChannel`: once armed, the TX buffer is untouched until CS rising edge; the already-armed async event is delivered cleanly during that transfer while the received Master command's `Ack`/`StatusResp` (tagged with `ackSeq = cmd.seq` and `FrameFlags::AckValid`) is staged for the immediately following transfer and signaled by pulsing `DATA_READY` LOW→HIGH.
