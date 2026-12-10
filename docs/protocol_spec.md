# Solvox STM32 ↔ Jetson SPI Protocol Specification

> **Contract:** `svx::firmware::protocol`
> **Protocol version:** 1
> **Status:** Milestone 2 contract baseline
> **Endpoints:** NVIDIA Jetson Nano SPI Master ↔ STM32G431 SPI Slave

This document is the authoritative wire-contract artifact for Milestone 2. The
Jetson implementation and STM32 implementation shall serialize bytes
explicitly from the definitions below; neither side may treat a wire buffer as
an in-memory C/C++ structure.

## 1. Link Layer

### 1.1 Electrical and SPI Parameters

| Property | Requirement |
| :--- | :--- |
| Bus controller | Jetson Nano `SPI0`, `/dev/spidev0.0`, **Master** |
| Peripheral | STM32G431, **hardware DMA Slave** |
| Logic levels | Jetson 1.8 V; STM32 3.3 V |
| Level shifting | Three Jetson→STM32 channels (`SCLK`, `MOSI`, `CS0`) and one STM32→Jetson channel (`MISO`) on the `TXU0304` (3+1); the remaining STM32→Jetson `DATA_READY` channel on one dedicated unidirectional shifter (`SN74AXC1T45` / `TXU0101`) |
| Prohibited shifting | Do not use auto-bidirectional `TXB0104`-class devices |
| SPI mode | Mode 0: `CPOL = 0`, `CPHA = 0` |
| Bit order | MSB first within each byte; 8 bits per word |
| Transfer framing | Active-low `CS0`, exactly 64 bytes per transfer |
| Transfer rate | Nominal 4–8 MHz; transfer duration is 128 µs at 4 MHz or 64 µs at 8 MHz |
| Idle byte stuffing | None |
| Framing protocol | None: `CS0` delimits each fixed-size frame; COBS is not used |
| DMA constraint | STM32 TX and RX use static DMA buffers; no heap and no per-byte CPU interrupt |
| Ready indication | Active-high STM32-to-Jetson `DATA_READY` |

The Jetson monitors `DATA_READY` with the **libgpiod v1** API required by L4T
Kernel 4.9. `DATA_READY = 0` means no non-`Idle` frame is currently staged.
`DATA_READY = 1` means the next SPI transfer has a valid asynchronous event or
reply staged in the slave TX DMA buffer.

The physical E-stop cuts TMC2209 driver enable (`EN`) directly in hardware.
The SPI `EmergencyStop` message is secondary software protection and is not a
replacement for the hardware path.

### 1.2 Serialization and Memory Rules

* Multi-byte integers are explicitly **little-endian**. For an unsigned 16-bit
  value, byte 0 is `value & 0xFF` and byte 1 is `(value >> 8) & 0xFF`.
* Signed 16-bit and signed 32-bit values use two's-complement little-endian
  representation.
* Static `FRAME_MTU = 64` byte buffers are reused for zero-copy DMA.
* Padding is deterministic: every unused payload byte is `0x00` on encode and
  must be `0x00` on decode.
* `#pragma pack`, packed structs, `reinterpret_cast`, `memcpy` from raw wire
  bytes into integer/struct fields, and unaligned typed accesses are prohibited.
* The shared codec is header-only, C++20, allocation-free, exception-free,
  RTTI-free, and independent of STM32, FreeRTOS, POSIX, Jetson, Qt, and
  simulation APIs.

The protocol delivers raw MCU state and encoder/step-derived angles only. The
scanner application remains the owner of camera-to-turntable extrinsic
calibration and conversion to the initial `SE(3)` pose supplied across the
separate `cuda_core` C-ABI. No CUDA ABI, mesh, depth, STL, or C++ object crosses
the SPI protocol boundary (§4.2).

## 2. Frame Format

Every `CS0` assertion clocks exactly 64 bytes in each direction. A Jetson
transaction therefore simultaneously sends a complete master frame on `MOSI`
and receives the slave frame prepared **before** that transaction on `MISO`.

### 2.1 Byte Layout

```text
Byte:   0       1       2         3         4       5       6      7       8      9
      +-------+-------+---------+---------+-------+-------+------+------+------+------+
      | 0x53  | 0x58  | version | msg_type| flags |len    | seq (u16 LE) | ackSeq... |
      |  'S'  |  'X'  |         |         |       |       | [6]  [7]    | [8]  [9]  |
      +-------+-------+---------+---------+-------+-------+------+------+------+------+
Byte:  10                         active payload                              61 62 63
      +--------------------------------------------------------------------+-------+
      | payload[0..payload_len-1], then zero padding through byte 61        |crc16 LE|
      +--------------------------------------------------------------------+-------+
```

| Offset | Size | Field | Wire type | Definition and validation |
| :--- | ---: | :--- | :--- | :--- |
| `0..1` | 2 | `magic` | bytes | `0x53 0x58` (`"SX"`); integer interpretation is little-endian `0x5853` |
| `2` | 1 | `protocol_version` | `u8` | `PROTOCOL_VERSION = 1` |
| `3` | 1 | `msg_type` | `u8` | `MessageType`; see §6 |
| `4` | 1 | `flags` | `u8` | Bit 0 `AckValid`, bit 1 `PendingEvent`; bits 2–7 zero |
| `5` | 1 | `payload_len` | `u8` | Active payload length, 0–52, exact for `msg_type` |
| `6..7` | 2 | `seq` | `u16 LE` | Sender sequence; wraps modulo 65536 |
| `8..9` | 2 | `ack_seq` | `u16 LE` | Acknowledged peer sequence when `AckValid = 1`; otherwise zero |
| `10..61` | 52 | `payload` | bytes | `payload_len` active bytes followed by `0x00` padding |
| `62..63` | 2 | `crc16` | `u16 LE` | CRC-16/CCITT-FALSE over bytes `0..61` |

Thus `FRAME_MTU = 64`, `FRAME_HEADER_SIZE = 10`,
`MAX_PAYLOAD_SIZE = 52`, and `FRAME_CRC_SIZE = 2`.

Frame bytes 0–9, the CRC trailer at 62–63, and the complete `Nack` and
`HandshakeResp` payload layouts are frozen across all future protocol versions.
A future incompatible change requires a controlled `PROTOCOL_VERSION` change
and must preserve enough of this envelope to return
`UnsupportedVersion`.

### 2.2 Flags

| Mask | Name | Meaning |
| ---: | :--- | :--- |
| `0x01` | `AckValid` | `ack_seq` contains the peer sequence being positively or negatively acknowledged |
| `0x02` | `PendingEvent` | At least one additional slave event is queued behind this outgoing frame |
| `0xFC` | Reserved | Must be zero |

`PendingEvent` is valid on slave-originated frames. An encoder may set it only
when the sender can truthfully queue another frame; receivers use it as a drain
hint, while `DATA_READY` level/edge remains authoritative.

All master frames **shall use `flags = 0`** in protocol v1. In particular, the
master must not use `PendingEvent` or `AckValid`; a CRC-valid master frame with
either bit set is decoded as `InvalidFlags`. Slave frames use `AckValid` for
replies and `PendingEvent` for queued asynchronous work.

## 3. CRC-16/CCITT-FALSE

### 3.1 Parameters

| Parameter | Value |
| :--- | :--- |
| Algorithm name | CRC-16/CCITT-FALSE |
| Width | 16 |
| Polynomial | `0x1021` |
| Initial value | `0xFFFF` |
| Input reflection (`RefIn`) | false |
| Output reflection (`RefOut`) | false |
| XOR output (`XorOut`) | `0x0000` |
| Covered bytes | frame bytes `[0..61]` |
| CRC storage | bytes `[62] = LSB`, `[63] = MSB` |
| Standard check value | ASCII `"123456789"` → `0x29B1` |

No CRC augmentation is applied. The CRC transmitted in a frame is the
little-endian representation of the final non-reflected register.

### 3.2 Reference Pseudocode

```text
crc = 0xFFFF
for each byte:
    crc ^= byte << 8
    repeat 8:
        if crc & 0x8000:
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF
        else:
            crc = (crc << 1) & 0xFFFF
return crc
```

## 4. Sequence, Acknowledgement, and Decode Rules

### 4.1 Sequence

* Master and slave maintain independent 16-bit sequence counters. Sequence zero
  is reserved for `Nop`, `Idle`, and an uninitialized/reset peer state.
* The first non-`Nop` master or slave frame uses `seq = 1`.
* Sequence increments use `0xFFFF → 0x0001`, explicitly skipping reserved zero.
* `Nop` always uses `seq = 0` and never requests an acknowledgement.
* `Idle` always has `seq = 0`, `ack_seq = 0`, `flags = 0`, and no payload.
* On an exact duplicate of the last valid peer `seq`, the slave shall not
  re-execute the command. It shall replay its cached positive or negative reply
  for that sequence into the next TX transfer.
  If the duplicate arrives before that command's reply has been staged, it
  returns `DuplicateSeq`, is not re-executed, and the original reply remains
  pending.
* `HandshakeReq` is a session reset: it resets the slave's expected peer
  sequence tracking before duplicate detection. A newly restarted master may
  therefore begin again at `HandshakeReq(seq=1)` without being dropped as a
  duplicate.

### 4.2 Replies and Acknowledgements

Every master command/request except `Nop` receives exactly one next-transfer
reply:

| Master frame | Normal slave reply |
| :--- | :--- |
| `HandshakeReq` | `HandshakeResp` |
| `Heartbeat` | `StatusResp` (the `ack_seq` is the heartbeat's `seq`) |
| `HomeAll`, `MoveTo`, `SetLed`, `EmergencyStop`, `ClearFaults`, `SetUiStatus`, `SetPairingPrompt`, `ShutdownAck` | `Ack` |
| `GetStatus` | `StatusResp` |
| Invalid request | `Nack` carrying the request sequence and reason |
| `Nop` | No acknowledgement |

The slave-originated reply sets `AckValid` and `ack_seq` to the matching master
frame's `seq`, unless it is `Idle`. A `Nack` payload additionally identifies the
rejected message type.

### 4.3 Strict Decode Order

Decoding follows this order so malformed data receives deterministic errors:

1. Reject a null raw pointer as `NullBuffer`.
2. Reject a span shorter than 64 bytes as `TruncatedFrame`.
3. Reject a span longer than 64 bytes as `OversizedFrame`.
4. Check `magic`; reject `BadMagic`. This quickly identifies all-`0x00` and
   all-`0xFF` floating/dead-bus transfers.
5. Recompute and compare CRC-16; reject `BadCrc`.
6. Check `protocol_version`; reject `UnsupportedVersion` while preserving the
   CRC-verified raw `seq` and `msg_type`.
7. Reject reserved flags as `InvalidFlags`.
   A slave frame with `AckValid = 1` and `ack_seq = 0` is also
   `InvalidFlags`, because zero cannot acknowledge a non-`Nop` peer frame.
8. If `AckValid = 0` and `ack_seq != 0`, reject `UnexpectedAckSeq`.
9. Reject `payload_len > 52` as `InvalidPayloadLength`.
10. Reject an unknown message ID as `UnknownMsgType`.
11. Validate direction; a slave-only type in a master frame, or a master-only
   type in a slave frame, becomes `WrongDirection`.
12. Require the exact payload length for the known message type; reject a
   mismatch as `InvalidPayloadLength`.
13. Verify all padding is zero; reject `NonZeroPadding`.
14. Decode and validate sequence role, payload enums, ranges, reserved bytes,
    and text padding; reject `InvalidPayloadValue`. Specifically, `seq = 0` on
    a non-`Nop`/non-`Idle` frame and `seq != 0` on `Nop`/`Idle` are invalid.

### 4.4 `DecodeError` to `NackReason`

| `DecodeError` | Wire `NackReason` | Nack metadata rule |
| :--- | :--- | :--- |
| `BadMagic` | No Nack | Count as bus fault; ignore; never dispatch payload |
| `NullBuffer`, `TruncatedFrame`, `OversizedFrame` | No wire Nack | Local API misuse/transport fault, not a 64-byte SPI frame |
| `BadCrc` | `BadCrc` | `AckValid=0`, `ack_seq=0`, `rejected_msg_type=0x00`, `detail=0` |
| `UnsupportedVersion` | `UnsupportedVersion` | CRC-valid `seq` may be acknowledged; `detail=PROTOCOL_VERSION` |
| `InvalidFlags` | `InvalidValue` | CRC-valid `seq`/type if available |
| `UnexpectedAckSeq` | `InvalidValue` | CRC-valid `seq`/type |
| `WrongDirection` | `UnknownMessage` | CRC-valid `seq`; rejected type is carried |
| `UnknownMsgType` | `UnknownMessage` | CRC-valid raw sequence/type |
| `InvalidPayloadLength` | `BadLength` | CRC-valid raw sequence/type |
| `NonZeroPadding` | `InvalidValue` | CRC-valid raw sequence/type |
| `InvalidPayloadValue` | `InvalidValue` | CRC-valid raw sequence/type |
| `DuplicateSeq` | Cached reply, not a Nack | Replay the cached outcome without re-execution |

A CRC failure is intentionally ambiguous: no header fields, sequence, or
message type are trusted, so the Nack has no acknowledgement correlation. A
`BadMagic` transfer—including all-`0x00` and all-`0xFF` MOSI—is ignored without
Nack and counted as a bus fault. It never refreshes liveness and can never
execute a command. This also bounds bus-noise/Nack feedback loops.

## 5. Next-Transfer Slave Reply Semantics

An SPI slave cannot know or install a response to bytes that are still being
received in the current transaction. The STM32 DMA TX buffer therefore contains
the response to an earlier transfer. Let `R(N)` denote the reply to master frame
`M(N)`:

```text
             Transaction N                         Transaction N+1
CS0      ____/                    \______________/                      \____
MOSI         [ M(N): command ]                      [ NOP or next command ]
MISO         [ R(N-1), Idle, or armed event ]       [ R(N) or queued event ]
DATA_READY       LOW after N if queue empty; HIGH when R(N) is armed
                  1. CS/DMA complete
                  2. deassert DATA_READY
                  3. process M(N)
                  4. serialize R(N) into TX DMA buffer
                  5. re-arm SPI TX/RX DMA and memory barrier
                  6. assert DATA_READY if TX is non-Idle
```

### 5.1 Command, NOP/Poll, and Acknowledgement

```text
Transfer 0  MOSI: HandshakeReq(seq=1), MISO: Idle
             STM32 validates request, arms HandshakeResp(ack_seq=1)
DATA_READY  LOW ----- / HIGH (reply armed)

Transfer 1  MOSI: Nop(seq=0),         MISO: HandshakeResp(seq=1, ack_seq=1)
             STM32 does not ACK the NOP; TX becomes Idle
DATA_READY  HIGH \ ---- LOW
```

`Nop` is both a harmless master command and an explicit poll. It is the
preferred MOSI content when the master initiates a transfer solely to clock a
slave reply or asynchronous event. `Nop` uses `seq = 0`.

### 5.2 Master Timing and Drain Contract

* `MIN_CS_TO_CS_GAP_US = 100`: the master shall leave at least 100 µs between
  the rising edge of one `CS0` and the falling edge of the next. This reserves
  the STM32 DMA-complete, RX-copy, reply-staging, barrier, and DMA-rearm
  window.
* A master transfer started before that gap has no defined command execution:
  the slave may still contain the previous transfer's TX frame, or its DMA may
  be `Idle`. Such a transfer produces no trustworthy MISO reply and the STM32
  shall not dispatch a partial/re-arm-racing command. The master records a bus
  timing fault and resynchronizes rather than inferring a command result.
* The master shall retain at most one outstanding non-`Nop` command. It waits
  for its matching `Ack`, response, or deterministic `Nack` before sending a
  different ordinary command. `EmergencyStop` is the sole safety exception and
  may supersede an outstanding operation; it is still generated and correlated
  as a normal frame.
* `DATA_READY_REPLY_TIMEOUT_MS = 100`: after `DATA_READY` asserts, the master
  shall initiate the draining transfer within 100 ms. A timeout increments a
  link fault and performs bounded resynchronization; it is not silent retry of
  arbitrary command payload.
* `COMMAND_REPLY_TIMEOUT_MS = 50`: if no correlated reply is received within
  50 ms, the master resends the same unanswered command with the same `seq`.
  Duplicate suppression makes this execution-safe. This exception to the
  one-outstanding-command rule never authorizes a different sequence.
  `EmergencyStop` is retried with the same sequence until acknowledged, even
  if the ordinary link-recovery path is active.
  The 50 ms timer starts at the end of the command transfer (`CS0` rising
  edge), and the master discards any duplicate reply whose `ack_seq` it has
  already handled.
* The master **shall drain with `Nop` while `DATA_READY` is high or the last
  slave frame has `PendingEvent` set**. It may not allow unrelated scheduled
  traffic to starve queued asynchronous events.
* Consecutive staged slave frames require a minimum
  `MIN_DATA_READY_LOW_PULSE_US = 5` low pulse. This ordering is mandatory: after
  a frame is clocked out, lower `DATA_READY`, mutate/re-arm the next DMA frame,
  hold low for at least 5 µs, then raise `DATA_READY`. This creates an observable
  edge for `libgpiod` even when the queue remains non-empty. The STM32 shall
  complete the DMA re-arm within the 100 µs `MIN_CS_TO_CS_GAP_US` window.

### 5.3 Busy and Late Behaviour

* Motion is not instant. A valid `MoveTo` receives `Ack` on the next transfer;
  `MotionReady` is emitted later after movement and `settle_ms`.
* If a mutually exclusive operation is already active, the STM32 replies
  `Nack(Busy)` or `Nack(InvalidState)` on the next transfer and does not discard
  the active operation.
* While `DATA_READY` is low, bounded `Nop` polling is permitted only to recover
  a missing event or satisfy the explicit command-retry path; periodic
  high-rate polling is not a substitute for the event line.
* If the Jetson sees `DATA_READY` high and delays its transfer, the staged frame
  remains immutable. New incoming master work cannot overwrite an armed TX DMA
  buffer until the current frame has been clocked out.
* A late/spurious `DATA_READY` event must be verified by line level. The master
  should issue a transfer only while high; if a received `Idle` and a still-high
  event disagree, the master performs a bounded resynchronization transfer and
  reports the fault.

### 5.4 Asynchronous Collision Safety

```text
Transfer K
    STM32 had already armed UiEvent; DATA_READY = HIGH
    MOSI: SetLed(seq=25)
    MISO: UiEvent(seq=8)                     <-- event delivered, never lost
    after CS rises: process SetLed, arm Ack(seq=9, ack_seq=25)

DATA_READY remains/pulses LOW->HIGH for the newly armed Ack

Transfer K+1
    MOSI: Nop(seq=0)
    MISO: Ack(seq=9, ack_seq=25)
```

If one or more events remain after an outgoing frame, that frame sets
`PendingEvent`. The STM32 re-arms the next queued event and guarantees a fresh
observable `DATA_READY` rising edge.

### 5.5 Version Mismatch

```text
Transfer 0  MOSI: HandshakeReq(header version=2, valid CRC, seq=1)
            MISO: Idle
            STM32 remains in HandshakePending and arms
                  Nack(UnsupportedVersion, rejected=HandshakeReq, detail=1)
Transfer 1  MOSI: Nop(seq=0)
            MISO: Nack(seq=1, ack_seq=1)
```

The check is performed after CRC validation. A version mismatch in the header
or a `HandshakeReq.protocol_version` mismatch is not an accepted handshake.
Motors remain disabled and motion commands receive `Nack(InvalidState)`.

### 5.6 CRC/Framing Recovery

```text
Transaction K: Master sends a frame with BAD CRC
               Slave stages Nack(BadCrc), with AckValid=0 and ack_seq=0
DATA_READY:    LOW -> HIGH
Transaction K+1: Master sends Nop; receives Nack on MISO
Transaction K+2: Master may resend the original command with the same seq
```

All-`0x00`, all-`0xFF`, and wrong magic are counted as bus faults and are
ignored without Nack. Truncated/out-of-range buffers are local transport/API
errors. Invalid data never refreshes heartbeat liveness.

### 5.7 `MoveTo` Completion

```text
Transfer N     MOSI: MoveTo(seq=10)     MISO: Idle
               STM32 accepts request and arms Ack
Transfer N+1   MOSI: Nop(seq=0)         MISO: Ack(seq=S, ack_seq=10)
               motion runs, then settle_ms elapses
DATA_READY     LOW --------------------- / HIGH
Transfer N+2   MOSI: Nop(seq=0)         MISO: MotionReady(command_seq=10)
               Jetson rejects camera frames until receive time + exposure
```

`HomeAll` follows the same completion rule: it receives the immediate `Ack`,
then signals homing completion using `MotionReady` with
`command_seq = HomeAll.seq`. Completion events are not represented by an
`Ack` alone.

### 5.8 Lost Slave Replies

If the slave event/reply that completed `MoveTo` or `HomeAll` is lost, the master
issues `GetStatus`. `StatusResp.last_motion_seq` reports the sequence of the
most recently completed or aborted motion command. This lets the master match
completion without restarting the move.

`ShutdownReq` has no initial request reply carrying its sequence into the
normal command path. The STM32 retransmits it into the asynchronous queue every
`SHUTDOWN_REQ_RETRANSMIT_MS = 500` until a valid `ShutdownAck` is received and
the normal frame's `Ack` is delivered, or the grace deadline expires. Retransmits
increment the slave frame `seq` but preserve the shutdown reason and grace
deadline semantics.

## 6. Message Catalogue

All payload offsets in this section are relative to payload byte 0. Add 10 for
the absolute frame offset. The canonical C++ names below are the names that
Step 3 shall implement. Where useful, the requested human-readable protocol
alias is shown in parentheses.

### 6.1 Message IDs and Directions

| ID | Canonical `MessageType` | Alias / role | Direction | Payload |
| ---: | :--- | :--- | :--- | ---: |
| `0x01` | `Nop` | `NOP` / poll | Master → Slave | 0 B |
| `0x02` | `Idle` | Slave DMA filler | Slave → Master | 0 B |
| `0x03` | `Ack` | positive acknowledgement | Slave → Master | 2 B |
| `0x04` | `Nack` | negative/error acknowledgement | Slave → Master | 4 B |
| `0x05` | `HandshakeReq` | `HELLO_REQ` | Master → Slave | 4 B |
| `0x06` | `HandshakeResp` | `HELLO_ACK` | Slave → Master | 12 B |
| `0x07` | `Heartbeat` | `HEARTBEAT_REQ` | Master → Slave | 4 B |
| `0x10` | `HomeAll` | `HOME_REQ` | Master → Slave | 4 B |
| `0x11` | `MoveTo` | `MOVE_TO_REQ` | Master → Slave | 12 B |
| `0x12` | `SetLed` | LED PWM command | Master → Slave | 4 B |
| `0x13` | `EmergencyStop` | `STOP_REQ`; `EMERGENCY_STOP` | Master → Slave | 2 B |
| `0x14` | `ClearFaults` | clear selected latched faults | Master → Slave | 2 B |
| `0x15` | `GetStatus` | `STATUS_REQ` | Master → Slave | 0 B |
| `0x20` | `MotionReady` | settled pose ready | Slave → Master | 12 B |
| `0x21` | `StatusResp` | `STATUS_RSP`, `HEARTBEAT_ACK` | Slave → Master | 18 B |
| `0x30` | `SetUiStatus` | `UI_DISPLAY_UPDATE` | Master → Slave | 48 B |
| `0x31` | `SetPairingPrompt` | pairing part of `UI_DISPLAY_UPDATE` | Master → Slave | 42 B |
| `0x32` | `UiEvent` | `UI_BUTTON_EVENT` / rotary event | Slave → Master | 8 B |
| `0x40` | `ShutdownReq` | MCU-initiated shutdown | Slave → Master | 4 B |
| `0x41` | `ShutdownAck` | host shutdown acceptance/status | Master → Slave | 4 B |

There are exactly 20 message IDs. Heartbeat acknowledgement and status request
acknowledgement intentionally use the same `StatusResp` frame. A normal stop
uses `EmergencyStop` with `latch_software_fault = 0`; a latched software E-stop
uses the same message with `latch_software_fault = 1`. Hardware E-stop remains
independent.

### 6.2 `Nop` (`0x01`) and `Idle` (`0x02`)

Both have `payload_len = 0`. Their only difference is direction and purpose:

* `Nop`: master poll that clocks a previously staged slave frame; never gets an
  `Ack`.
* `Idle`: default slave frame when no reply/event is staged; `DATA_READY` is low.

### 6.3 `Ack` (`0x03`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0 | 1 | `acked_msg_type` | `MessageType` of the command being accepted |
| 1 | 1 | `system_state` | Valid `SystemState` |

The frame `ack_seq` identifies the accepted master frame.

### 6.4 `Nack` (`0x04`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0 | 1 | `reason` | `NackReason` |
| 1 | 1 | `rejected_msg_type` | Raw received type when CRC/trust permits; otherwise `0x00` |
| 2..3 | 2 | `detail` | Reason-specific little-endian `u16` |

For `UnsupportedVersion`, `detail` is the supported `PROTOCOL_VERSION`. For range errors
it may be the first invalid payload offset. It is `0` where no detail applies.

### 6.5 `HandshakeReq` / `HELLO_REQ` (`0x05`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0 | 1 | `protocol_version` | Must equal 1 |
| 1 | 1 | `host_capabilities` | Bitmask from `HostCapabilities`; unknown bits zero |
| 2 | 1 | `session_flags` | Reserved for future use; v1 must be zero |
| 3 | 1 | `reserved` | Zero |

`HostCapabilities` is bit 0 `CanDisplayPairingPrompt`; all other v1 bits are
reserved.

### 6.6 `HandshakeResp` / `HELLO_ACK` (`0x06`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0 | 1 | `protocol_version` | 1 |
| 1 | 1 | `capabilities` | Bitmask from `McuCapabilities` |
| 2 | 1 | `fw_major` | Firmware major |
| 3 | 1 | `fw_minor` | Firmware minor |
| 4..5 | 2 | `fw_patch` | `u16 LE` |
| 6 | 1 | `system_state` | Valid `SystemState` |
| 7 | 1 | `reserved` | Zero |
| 8..9 | 2 | `fault_flags` | `u16 LE` `FaultFlags` |
| 10..11 | 2 | `heartbeat_timeout_ms` | `500` in protocol v1 |

`McuCapabilities`: bit 0 turntable encoder, bit 1 tilt encoder fitted (otherwise
tilt is homing plus step count), bit 2 OLED/UI, bit 3 clean power sequencer.
Unspecified bits are zero.

### 6.7 `Heartbeat` / `HEARTBEAT_REQ` (`0x07`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0..3 | 4 | `host_uptime_ms` | `u32 LE`, wraps modulo 2³² |

The Jetson sends one nominally every `HEARTBEAT_PERIOD_MS = 100`. The
`StatusResp` carrying the matching `ack_seq` is its `HEARTBEAT_ACK`.

### 6.8 Motion Commands

#### `HomeAll` / `HOME_REQ` (`0x10`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0..1 | 2 | `timeout_ms` | `u16 LE`; 0 selects firmware default |
| 2 | 1 | `flags` | zero in v1 |
| 3 | 1 | `reserved` | zero |

#### `MoveTo` / `MOVE_TO_REQ` (`0x11`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0..3 | 4 | `turntable_mdeg` | `i32 LE`, -360000 through +720000 millidegrees |
| 4..7 | 4 | `tilt_mdeg` | `i32 LE`, -45000 through +90000 millidegrees |
| 8..9 | 2 | `settle_ms` | `u16 LE`, 0 through 10000 |
| 10 | 1 | `move_flags` | zero in v1 |
| 11 | 1 | `reserved` | zero |

The request is accepted only after a successful handshake, in a valid motion
state, with no active hardware/software E-stop. Its `Ack` precedes completion.

#### `SetLed` (`0x12`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0..1 | 2 | `pwm_permille` | `u16 LE`, 0 through 1000 |
| 2..3 | 2 | `reserved` | `u16 LE = 0` |

#### `EmergencyStop` / `STOP_REQ` (`0x13`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0 | 1 | `reason` | `StopReason` |
| 1 | 1 | `latch_software_fault` | 0 or 1 |

`0` requests an immediate controlled stop without adding a latched software
fault; `1` also latches the software E-stop fault. In every case the physical
hardware E-stop signal remains authoritative and can cut TMC2209 `EN` without
software or SPI. Once the frame CRC is valid, `EmergencyStop` is accepted in
**every** `SystemState`, including `HandshakePending` and `Fault`; it never
returns `InvalidState` or `Busy`.

#### `ClearFaults` (`0x14`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0..1 | 2 | `fault_mask` | `FaultFlags` mask; attempts to clear hardware-active causes fail |

#### `GetStatus` / `STATUS_REQ` (`0x15`)

No payload. The slave next-transfer reply is `StatusResp`. Once CRC-valid,
`GetStatus` is accepted in **every** `SystemState`, including
`HandshakePending` and `Fault`.

### 6.9 `MotionReady` (`0x20`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0..3 | 4 | `actual_turntable_mdeg` | `i32 LE`; turntable magnetic/quadrature encoder angle |
| 4..7 | 4 | `actual_tilt_mdeg` | `i32 LE`; tilt encoder angle when fitted, otherwise homing + step count |
| 8..9 | 2 | `command_seq` | `u16 LE`; `MoveTo` or `HomeAll` sequence represented by this settled pose |
| 10 | 1 | `motion_flags` | bit 0 encoder-valid; bit 1 tilt-step-derived; other bits zero |
| 11 | 1 | `reserved` | zero |

`MotionReady` **has no `timestamp_us` field**. The Jetson owns capture timing:
it timestamps receipt on local `CLOCK_MONOTONIC` and, due to the D415 rolling
shutter, rejects/discards depth and color frames arriving before:

```text
t_receive(MotionReady) + one camera exposure interval
```

### 6.10 `StatusResp` / `STATUS_RSP` (`0x21`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0 | 1 | `system_state` | Valid `SystemState` |
| 1 | 1 | `limit_flags` | `LimitFlags` |
| 2..3 | 2 | `fault_flags` | `FaultFlags`, `u16 LE` |
| 4..7 | 4 | `actual_turntable_mdeg` | `i32 LE` |
| 8..11 | 4 | `actual_tilt_mdeg` | `i32 LE` |
| 12..13 | 2 | `mcu_temp_deci_c` | `i16 LE`, tenths of degree Celsius |
| 14..15 | 2 | `led_pwm_permille` | `u16 LE`, 0–1000 |
| 16..17 | 2 | `last_motion_seq` | `u16 LE`; 0 if no motion command has completed/aborted, otherwise the latest `HomeAll`/`MoveTo` `seq` |

`StatusResp` also serves as `HEARTBEAT_ACK`: its frame-level `ack_seq` is the
corresponding `Heartbeat.seq` and `AckValid` is set.

The asynchronous queue may also enqueue an unsolicited `StatusResp` with
`AckValid=0`, `ack_seq=0` for host-loss, hardware E-stop, limit trips, or aborted
motion. This is part of `SlaveChannel::enqueueAsync()`'s scope, alongside
`MotionReady`, `UiEvent`, and `ShutdownReq`.

### 6.11 UI Display and Pairing

#### `SetUiStatus` / `UI_DISPLAY_UPDATE` (`0x30`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0 | 1 | `screen_mode` | `UiScreenMode` |
| 1 | 1 | `link_flags` | `PcLinkFlags` |
| 2..5 | 4 | `usb_ipv4` | Four octets, network host shown as numeric IPv4; `192.168.55.1` → C0 A8 37 01 |
| 6..9 | 4 | `lan_ipv4` | Four octets; `0.0.0.0` means unavailable |
| 10 | 1 | `scan_progress_pct` | 0–100, or `0xFF` for not applicable |
| 11 | 1 | `reserved` | zero |
| 12..13 | 2 | `completed_views` | `u16 LE` |
| 14..15 | 2 | `total_views` | `u16 LE` |
| 16..47 | 32 | `status_text` | NUL-padded printable ASCII; zero or more trailing NULs; all 32 bytes may be non-NUL |

#### `SetPairingPrompt` (`0x31`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0 | 1 | `action` | 0 dismiss, 1 show |
| 1 | 1 | `reserved` | zero |
| 2..3 | 2 | `pairing_request_id` | `u16 LE` |
| 4..7 | 4 | `client_ipv4` | Four octets |
| 8..15 | 8 | `verification_code` | NUL-padded printable ASCII; zero or more trailing NULs; all 8 bytes may be non-NUL |
| 16..39 | 24 | `client_label` | NUL-padded printable ASCII; zero or more trailing NULs; all 24 bytes may be non-NUL |
| 40..41 | 2 | `timeout_sec` | `u16 LE`; 0 is invalid for `show` |

Together, `SetUiStatus` and `SetPairingPrompt` form the complete OLED/UI display
update contract, including USB and GbE LAN addresses, scan state, and a
physical-presence LAN pairing prompt/code.

#### `UiEvent` / `UI_BUTTON_EVENT` (`0x32`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0 | 1 | `event_type` | `UiEventType` |
| 1 | 1 | `control_id` | `UiControlId` |
| 2..3 | 2 | `rotary_delta` | `i16 LE`; 0 for button-only events |
| 4..5 | 2 | `pairing_request_id` | `u16 LE`; zero unless pairing-related |
| 6..7 | 2 | `reserved` | zero |

### 6.12 Shutdown

#### `ShutdownReq` (`0x40`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0 | 1 | `reason` | `ShutdownReason` |
| 1 | 1 | `reserved` | zero |
| 2..3 | 2 | `grace_period_ms` | `u16 LE`; v1 defaults to 15000 |

#### `ShutdownAck` (`0x41`)

| Payload offset | Size | Field | Type/range |
| :--- | ---: | :--- | :--- |
| 0 | 1 | `status` | `ShutdownAckStatus` |
| 1 | 1 | `reserved` | zero |
| 2..3 | 2 | `estimated_power_off_ms` | `u16 LE` |

## 7. Enumerations and Invariants

All unknown numeric values are rejected as `InvalidPayloadValue`; enum members
not listed here are reserved. Text fields contain bytes `0x20..0x7E`, followed
by zero or more `0x00` bytes. A non-NUL byte after the first NUL, a control
character, or non-ASCII byte is invalid.

### 7.1 `NackReason`

| Value | Name | Meaning |
| ---: | :--- | :--- |
| `0x01` | `BadCrc` / `ERR_BAD_CRC` | CRC mismatch |
| `0x02` | `UnsupportedVersion` / `ERR_BAD_VERSION` | Header or handshake version unsupported |
| `0x03` | `BadLength` / `ERR_BAD_LENGTH` | Wrong message-type payload length (`>52`, undersized, or oversized) |
| `0x04` | `UnknownMessage` / `ERR_UNKNOWN_MSG` | Unknown `msg_type` |
| `0x05` | `Busy` / `ERR_BUSY` | Request conflicts with active operation |
| `0x06` | `InvalidState` / `ERR_INVALID_STATE` | Request not legal in current state |
| `0x07` | `EStopActive` / `ERR_ESTOP_ACTIVE` | Hardware or software E-stop prevents operation |
| `0x08` | `InvalidValue` / `ERR_INVALID_VALUE` | Range, enum, reserved byte, or semantic failure |
| `0x09` | `BadMagic` / `ERR_BAD_MAGIC` | Local decode symbol only; framing marker absent; never transmitted as a wire Nack |
| `0x0A` | `InternalFault` / `ERR_INTERNAL_FAULT` | Receiver cannot safely process valid request |

### 7.2 `SystemState`

| Value | Name | Meaning |
| ---: | :--- | :--- |
| `0x00` | `Boot` | Initialization not complete |
| `0x01` | `HandshakePending` | Motors disabled pending protocol agreement |
| `0x02` | `Idle` | Ready, no active motion |
| `0x03` | `Homing` | Homing in progress |
| `0x04` | `Moving` | Motion profile active |
| `0x05` | `Settling` | Motion ended; settle timer active |
| `0x06` | `Fault` | One or more safety/software faults active |
| `0x07` | `ShuttingDown` | Clean shutdown in progress |

### 7.3 Fault and Limit Bitmasks

`FaultFlags` is `u16` and may contain multiple values:

| Bit | Name |
| :--- | :--- |
| `0x0001` | `HardwareEStop` |
| `0x0002` | `SoftwareEStop` |
| `0x0004` | `HostHeartbeatTimeout` |
| `0x0008` | `SpiError` |
| `0x0010` | `TurntableLimitOrHomeFault` |
| `0x0020` | `TiltLimitOrHomeFault` |
| `0x0040` | `EncoderFault` |
| `0x0080` | `MotorDriverFault` |
| `0x0100` | `WatchdogReset` |
| `0x0200` | `Overtemperature` |
| `0xFC00` | Reserved; must be zero |

`LimitFlags` is `u8`:

| Bit | Name |
| :--- | :--- |
| `0x01` | `TurntableMinLimit` |
| `0x02` | `TurntableMaxLimit` |
| `0x04` | `TiltMinLimit` |
| `0x08` | `TiltMaxLimit` |
| `0x10` | `HardwareEStopAsserted` |
| `0xE0` | Reserved; must be zero |

`FaultFlags::HardwareEStop` is latched history that a hardware E-stop
interrupted the session and requires safe acknowledgement/clear.
`LimitFlags::HardwareEStopAsserted` is the live physical input; it remains set
only while the switch is active. A live asserted E-stop cannot be cleared
through `ClearFaults`.

### 7.4 UI, Stop, and Shutdown Enumerations

* `StopReason`: `0=HostCommand`, `1=EmergencyOperator`, `2=LimitSafety`,
  `3=HostLoss`.
* `UiScreenMode`: `0=Boot`, `1=Ready`, `2=Scanning`, `3=Fault`,
  `4=Pairing`, `5=ShuttingDown`.
* `PcLinkFlags`: bit 0 USB link available, bit 1 LAN link available,
  bit 2 USB client connected, bit 3 LAN client connected, bit 4 exclusive
  control lease held; bits 5–7 reserved.
* `UiEventType`: `0=ButtonPress`, `1=ButtonRelease`, `2=RotaryDelta`,
  `3=PairingAccepted`, `4=PairingRejected`.
* `UiControlId`: `0=Select`, `1=Back`, `2=Rotary`, `3=PairingPrompt`.
* `PairingPromptAction`: `0=Dismiss`, `1=Show`.
* `ShutdownReason`: `0=PowerButtonPress`, `1=Reserved`,
  `2=WatchdogPowerPolicy`, `3=CriticalFault`. Protocol v1 has no
  master-initiated shutdown-request message; Jetson-initiated OS shutdown is a
  separate platform control path. Encoding value 1 is invalid, and decoding it
  returns `InvalidPayloadValue`.
* `ShutdownAckStatus`: `0=Rejected` means the Jetson refuses orderly shutdown
  and the STM32 must retain power and leave `ShuttingDown`; `1=AcceptedPoweringOff`
  means shutdown is immediate; `2=AcceptedSyncingFilesystems` means the Jetson
  is flushing and `estimated_power_off_ms` is the estimate; `3=Deferred` means
  the host intentionally postpones the request and expects continued
  `ShutdownReq` retransmission until acceptance or the bounded grace deadline.

## 8. Heartbeat, Watchdog, and Camera Synchronization

| Constant | Value | Contract |
| :--- | ---: | :--- |
| `HEARTBEAT_PERIOD_MS` | 100 | Nominal Jetson `Heartbeat` rate, 10 Hz |
| `DEFAULT_HOST_LOSS_TIMEOUT_MS` | 500 | Five nominal periods |

A "valid frame" for liveness is exactly a frame decoded with
`DecodeError::None`. A valid `Nop` **does not** refresh the host-loss timer
because it is only a transport poll. A valid `Heartbeat`, or any other valid
non-`Nop` master command/request, does refresh it—even when application-state
validation subsequently produces `Nack(Busy)` or `Nack(InvalidState)`.

After 500 ms in `Idle`, `Homing`, `Moving`, or `Settling` without such a valid
non-`Nop` master frame, the STM32 shall:

1. initiate the fastest controlled stop consistent with safe driver/limit
   behaviour;
2. set `FaultFlags::HostHeartbeatTimeout`;
3. enter `SystemState::Fault`;
4. asynchronously report status/fault via `DATA_READY`;
5. keep the hardware E-stop behavior independent of heartbeat processing.

Malformed frames do not refresh the timer. `MOTION_READY` carries pose only and
does not provide a timestamp.

```text
t=0 ms       Jetson -> STM32: Heartbeat(seq=n), CRC valid
             STM32 schedules next-transfer StatusResp; host-loss timer = 0
t≈100 ms     next Heartbeat
...
t=500 ms     no valid Heartbeat/non-Nop command observed since t=0
             STM32 controlled stop -> Fault(HostHeartbeatTimeout)
             async StatusResp(AckValid=0) -> DATA_READY HIGH
             Jetson drains StatusResp with Nop(seq=0)
```

## 9. Clean-Shutdown Sequence

```text
Operator        STM32                                     Jetson
   | power down  |                                         |
   |------------>| stop motion; enter ShuttingDown         |
   |             | arm ShutdownReq; DATA_READY = HIGH ---->|
   |             |<----------------------------------------| clock event with NOP
   |             |                                         | notify clients; flush /data
   |             |<---- ShutdownAck(accepted/poweroff ms) --|
   |             | arm Ack for next transfer ------------->|
   |             |<---------------- NOP -------------------|
   |             | Ack clocks out on MISO                  |
   |             |          MOD_SLEEP* / OS poweroff ------>|
   |             | wait no longer than grace_period_ms      |
   +-------------+ de-assert power sequencer enable --------+
```

The STM32 never cuts power merely because a desktop client disconnected. It
waits for the Jetson `ShutdownAck` and power sequencer `MOD_SLEEP*` indication,
bounded by the request's grace period, before system power-off. The Jetson
must flush filesystems/exports before issuing poweroff.

## 10. Golden Wire Frames

These vectors are normative for codec and Step 6 GoogleTest parity. Each row
spans all 64 bytes, shown by `00..15`, `16..31`, `32..47`, and `48..63`.

### 10.1 `Nop(seq=0)`

```text
00: 53 58 01 01 00 00 00 00 00 00 00 00 00 00 00 00
16: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
32: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
48: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 E6 AA
```

CRC over bytes `0..61`: `0xAAE6`, transmitted as `E6 AA`.

### 10.2 `HandshakeReq(seq=1, version=1)`

Host/session capability bytes and reserved byte are zero.

```text
00: 53 58 01 05 00 04 01 00 00 00 01 00 00 00 00 00
16: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
32: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
48: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 8D 7A
```

CRC: `0x7A8D`, transmitted as `8D 7A`.

### 10.3 `MoveTo(seq=10)`

Fields: `turntable_mdeg=90000` (`+90°`), `tilt_mdeg=-30000` (`-30°`),
`settle_ms=250`, zero flags/reserved.

```text
00: 53 58 01 11 00 0C 0A 00 00 00 90 5F 01 00 D0 8A
16: FF FF FA 00 00 00 00 00 00 00 00 00 00 00 00 00
32: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
48: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 95 D3
```

CRC: `0xD395`, transmitted as `95 D3`.

### 10.4 `MotionReady(seq=2, commandSeq=10)`

Fields equal the prior example: `actual_turntable_mdeg=90000`,
`actual_tilt_mdeg=-30000`, `command_seq=10`, zero flags/reserved.

```text
00: 53 58 01 20 00 0C 02 00 00 00 90 5F 01 00 D0 8A
16: FF FF 0A 00 00 00 00 00 00 00 00 00 00 00 00 00
32: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
48: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 B3 0C
```

CRC: `0x0CB3`, transmitted as `B3 0C`.

### 10.5 `Nack(UnsupportedVersion, rejected=HandshakeReq, detail=1)`

Slave `seq=3`, frame `ack_seq=1`, `AckValid=1`.

```text
00: 53 58 01 04 01 04 03 00 01 00 02 05 01 00 00 00
16: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
32: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
48: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 44 8D
```

CRC: `0x8D44`, transmitted as `44 8D`. `detail=1` identifies the highest
protocol version supported by this receiver.

## 11. Test Obligations

Milestone 2 tests shall derive fixtures directly from this specification and
verify, at minimum:

* all 20 messages round-trip without heap allocation;
* byte parity for every golden vector, plus boundary-value vectors;
* standard CRC check `"123456789" → 0x29B1`;
* all 512 single-bit mutations of a 64-byte frame are rejected;
* truncated, oversized, null, wrong-magic, CRC-corrupt, unknown-type,
  wrong-length, reserved-bit, non-zero-padding, and invalid-value rejection;
* all-`0x00` and all-`0xFF` frames are rejected;
* 16-bit sequence rollover `0xFFFE → 0xFFFF → 0x0001`, explicitly skipping
  reserved zero;
* at least one million deterministic fuzz iterations without acceptance of a
  CRC-mismatched frame;
* transfer N reply causality, `Nop` behavior, `PendingEvent`, collision safety,
  and version-mismatch `Nack`;
* ARM builds contain no forbidden heap/exception symbols and meet the 128 KiB
  Flash / 32 KiB SRAM constraints.
