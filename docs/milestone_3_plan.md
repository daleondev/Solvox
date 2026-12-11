# Milestone 3 Implementation Plan: Protocol Definition — PC ↔ Jetson (TCP Contract)

> **Target Specification:** `docs/PROJECT_SPEC.md` (§3 Domains C & E, §4.2–§4.3, §5.1, §6, §7 Milestone 3, §8)
> **Contract Artifacts:** `docs/desktop_api_spec.md` & `src/shared/api/client/` (`svx::api::client` v1.0)
> **Status:** Ready for Implementation
> **Milestone Exit Gate:** All Milestone 3 exit criteria in `docs/PROJECT_SPEC.md` §7 verified inside the pinned DevContainer (`./scripts/devcontainer.sh run ...`) with green headless `client-*` (Qt-free) and `scanner-desktop-*` checks on a PR into `develop`.

---

## 1. Overview & Scope

### 1.1 Goal of Milestone 3
Milestone 3 (**"Protocol Definition: PC ↔ Jetson (TCP Contract)"**) locks down the byte-level TCP wire specification and shared header-only C++20 codec between the **Scanner Application** (`src/firmware/scanner/`, GCC 11+) and the **Native Desktop Client** (`src/apps/client/`, Qt-free core + Qt 6 UI) before either endpoint's socket runtime is built in Milestones 7 and 8:

1. **Authoritative Wire Specification (`docs/desktop_api_spec.md`):** Defines TCP port `47800` transport rules (`USB0` `192.168.55.1` / LAN `solvox.local`), the 24-byte little-endian frame header, Castagnoli CRC-32C parameters and check vector (`"123456789"` → `0xE3069283`), `API_VERSION_MAJOR.MINOR` (`1.0`) negotiation, physical-presence LAN pairing + per-session HMAC-SHA256 challenge-response, exclusive `Controller`/`Observer` control lease, 1 Hz `Ping`/`Pong` keepalive, bounded `BulkBegin`/`BulkChunk`/`BulkEnd`/`BulkCancel` streaming, and the indexed mesh + deviation wire format.
2. **Header-Only Zero-Allocation C++20 Library (`src/shared/api/client/`):** Qt-free, OS-free, exception-safe, allocation-free codec and incremental `FrameReader` in namespace `svx::api::client` using explicit little-endian byte serialization (never `#pragma pack` or `reinterpret_cast` struct overlays).
3. **Host Verification & Allocation-Gate Suite (`src/shared/api/client/tests/`):** GoogleTest suite executed identically under `client-{debug,release}` (headless, without a Qt SDK installed) and `scanner-desktop-{debug,release}`.

### 1.2 Current M1 Baseline & Out-of-Scope Boundaries
* **Current M1 Baseline (`src/shared/api/client/`):**
  * `CMakeLists.txt` defines `svx_api_client` (`svx::api::client`) as a C++20 `INTERFACE` library exposing `include/desktop_api_placeholder.hpp` (`API_VERSION_MAJOR = 0U`, `API_VERSION_MINOR = 1U`).
  * `tests/CMakeLists.txt` + `tests/test_client_api_smoke.cpp` register the placeholder `client-api-smoke` test.
* **Explicitly Out of Scope (Deferred):**
  * **M7 (`src/firmware/scanner/`):** Non-blocking POSIX TCP listener on `:47800`, `SO_SNDBUF` tuning, NVMe STL CAD uploads plus STL/OBJ/PLY export sinks, pairing secret persistence, and STM32 OLED pairing prompt relay.
  * **M8 (`src/apps/client/`):** `QTcpSocket` worker thread, client-side vertex normal computation, and Qt Quick 3D viewport/QML UI.
  * **Transport TLS / PKI:** Out of scope for v1 (`:47800` runs over direct `USB0` or a trusted workshop/lab LAN, never internet-exposed).
* **Cross-Pillar Handoff Check (`docs/PROJECT_SPEC.md` §4.5, §8.3):** Pure Software Pillar contract. Zero changes to `hardware/contracts/pinout_contract.md`, `hardware/exports/carrier_pcb.step`, or `mechanical/contracts/kinematics_contract.json`; no Hardware/Construction Lead or human-PM cross-pillar coordination is required.

### 1.3 Resource, Memory & Timing Budgets

| Resource / Parameter | Contract Limit | Milestone 3 Enforcement Mechanism |
| :--- | :--- | :--- |
| **Core Codec & `FrameReader` Heap** | **`0 B`** internal dynamic allocation | `FrameReader` operates over a caller-supplied `std::span<std::byte>` scratch buffer; verified via `operator new` counting tests |
| **Jetson `desktop_link` RAM Cap** | **`≤ 32 MiB`** total, **≤ 4 TCP sessions** (`4 GiB` shared system budget; TSDF ≤ 1.2–1.5 GiB) | Per-connection state permits one upload + one download; per-type caps reject at byte 24; chunks capped at `256 KiB` (`SO_SNDBUF = 256 KiB`) |
| **Control Payload Cap** | **`≤ 64 KiB`** (`65,536 B`), tighter per-message caps | `maxPayloadBytes(MessageType)` enforced before buffering payload bytes |
| **Bulk Chunk & Transfer Caps** | Chunk **`≤ 256 KiB`**; STL CAD upload **`≤ 100 MiB`**; export download **`≤ 256 MiB`** (streamed) | `BulkBegin.totalBytes` validated against kind cap; mesh total must equal its exact descriptor-derived formula |
| **Mesh Geometry Caps** | **`≤ 2,000,000` vertices**, **`≤ 4,000,000` triangles** | `MeshDescriptor` & `MeshStreamValidator` enforce counts and every triangle index `< vertexCount` |
| **Keepalive & Lease Timeout** | `1 Hz` `Ping`/`Pong`; **`5,000 ms`** session/lease drop | Constants `PING_INTERVAL_MS = 1000`, `SESSION_TIMEOUT_MS = 5000`; client loss never halts STM32 SPI heartbeat |

### 1.4 Living Architecture Impact (`docs/PROJECT_SPEC.md` §8)
* **Classification:** Cross-module contract formalization (`svx::api::client` `0.1` placeholder → `1.0` baseline) governed by §8.3.
* **Same-PR Updates Required:** Commit `docs/desktop_api_spec.md`, update `docs/PROJECT_SPEC.md` §4.3 (if any message/field names are refined) and append an M3 entry to **§8.4 Architecture Change Log** (keeping §4.2 `cuda_core` welded-mesh deviation index alignment intact), and verify both consumer domains (`scanner` and `client`).

---

## 2. Wire & Library Contract Summary (`svx::api::client` v1.0)

### 2.1 Transport, 24-Byte Little-Endian Header & CRC-32C
* **TCP Endpoint:** Default port `DEFAULT_TCP_PORT = 47800U`. Every frame consists of a fixed **24-byte LE header** followed by `0 .. payloadLen` payload bytes. Framing and payload errors follow the normative §10 action table in `docs/desktop_api_spec.md`; in particular `flags` must be zero.

```text
Offset: 0..3 (4B)      4..5 (u16)     6..7 (u16)    8..9 (u16)  10..11 (u16)
       +--------------+---------------+-------------+------------+--------------+
       | magic "SVXD" | versionMajor  | versionMinor| msgType    | flags (=0)  |
       +--------------+---------------+-------------+------------+--------------+
       12..15 (u32)   16..19 (u32)   20..23 (u32)
       +--------------+--------------+----------------+
       | payloadLen   | seq          | crc32c payload |
       +--------------+--------------+----------------+
```

* **CRC-32C (Castagnoli):** Polynomial `0x1EDC6F41` (bit-reflected `0x82F63B78`), `init = 0xFFFFFFFFU`, `refIn = true`, `refOut = true`, `xorOut = 0xFFFFFFFFU`. Empty payload (`payloadLen == 0`) yields `0x00000000U`; ASCII `"123456789"` yields **`0xE3069283U`**.
* **Version Negotiation (`API_VERSION_MAJOR = 1U`, `API_VERSION_MINOR = 0U`):**
  * Every frame carries `versionMajor`/`versionMinor`; the `Hello` payload has no duplicate version fields.
  * `versionMajor != 1U` → reply `Nack(NackReason::Incompatible)` and close the socket, except never reply to an incoming `Nack`.
  * Minor versions are **additive**: unknown `msgType` with `payloadLen <= MAX_CONTROL_PAYLOAD_BYTES` (`64 KiB`) and valid CRC-32C triggers `Nack(NackReason::Unsupported)` (referencing `seq`) without dropping the connection; known message decoders ignore trailing bytes beyond the v1.0 wire fields.

### 2.2 Trust Model, Pairing, Lease & Message Catalogue
* **Authentication & Session Roles:**
  * Trust is derived from the accepted socket's **local address** by longest-prefix `--trust-cidr` match (`192.168.55.0/24=usb` in production; `127.0.0.1/32=usb`, `127.0.0.2/32=lan` in SIL; unmatched LAN).
  * USB peers receive `HelloAck{authRequired = false}` and are authenticated immediately as `ClientRole::Observer`.
  * LAN peers receive `HelloAck{authRequired = true, authNonce = 16 random bytes}`:
    * **First-time pairing:** Client sends `PairingRequest{clientName}`; after physical operator confirmation via STM32 rotary/button + OLED prompt, scanner rotates its single device-wide pairing secret and replies `PairingResult{approved = true, pairingSecret = 16 bytes}`. The secret is cleartext only in this trusted-LAN message and the current connection transitions directly to `Authenticated/Observer`.
    * **Subsequent connections:** Client sends `AuthResponse{clientNonce[16], hmacSha256[32]}` where `hmacSha256 = HMAC-SHA256(pairingSecret, "SVXD-AUTH-v1" || serverAuthNonce || clientNonce || clientVersionMajorLE || clientVersionMinorLE || serverVersionMajorLE || serverVersionMinorLE)`. Failed auth sends `AuthResult(authenticated=0)` and permits at most three attempts; the third result is sent before close.
  * **Exclusive Control Lease:** At most one authenticated session holds `ClientRole::Controller` via `AcquireControl` / `ReleaseControl`; other sessions remain `Observer` (receive telemetry/previews/results; control commands return `Nack(NackReason::LeaseRequired)` or `Nack(NackReason::LeaseHeld)`).

| Category | ID Range | Messages & Per-Type Payload Caps |
| :--- | :--- | :--- |
| **Session & Auth** | `0x0001–0x000F` | `Hello` (`64 B`), `HelloAck` (`64 B`), `PairingRequest` (`96 B`), `PairingResult` (`32 B`), `AuthResponse` (`64 B`), `AuthResult` (`16 B`), `Ping` (`8 B`), `Pong` (`8 B`), `AcquireControl` (`8 B`), `ReleaseControl` (`8 B`), `ShutdownNotice` (`16 B`), `Nack` (`64 B`) |
| **Scanner Control** | `0x0010–0x002F` | `StartScan(ScanParams)` (`64 B`), `AbortScan` (`8 B`), `HomeAll` (`8 B`), `SetLed` (`8 B`), `RunCompare(meshId, cadId)` (`32 B`), `SubscribePreview` (`16 B`), `CadUploadBegin` (`128 B`), `MeshDownloadRequest` (`32 B`), `ExportRequest(format, withDeviation)` (`32 B`) |
| **Device → PC Telemetry** | `0x0030–0x003F` | `Status` (`128 B`), `PreviewFrame` (JPEG header + bytes, **`≤ 256 KiB`**), `Event` (`128 B`), `ScanResult` (`64 B`), `CompareResult(CompareStats)` (`96 B`), `CadUploadResult` (`64 B`) |
| **Bounded Bulk Stream** | `0x0040–0x004F` | `BulkBegin` (`128 B`, declares `transferId`, `BulkKind`, `totalBytes`, metadata), `BulkChunk` (`16 B` chunk header + data, **`≤ 256 KiB`** total payload), `BulkEnd` (`16 B`: `transferId`, `totalBytes`, `totalCrc32c`), `BulkCancel` (`16 B`: `transferId`, `reason`) |

* **`NackReason` Enum (`u16`):** `Incompatible`, `Unsupported`, `Unauthorized`, `LeaseRequired`, `LeaseHeld`, `InvalidPayload`, `InvalidState`, `Busy`, `ResourceLimit`, `TransferCrcMismatch`, `NotFound`.
  A protocol implementation must never answer an incoming `Nack` with another `Nack`.

### 2.3 Mesh & Deviation Streaming Format
Mesh downloads stream via `BulkBegin(BulkKind::MeshDownload)` → `BulkChunk`s → `BulkEnd(totalCrc32c)` containing a contiguous logical byte stream:
1. **`MeshDescriptor` (`48 B` LE):** `meshId (u64)`, `vertexCount (u32 <= 2,000,000)`, `triangleCount (u32 <= 4,000,000)`, `attributeMask (u32: Positions | Indices | Deviation)`, `reserved (u32 = 0)`, `bboxMinMm (f32×3)`, `bboxMaxMm (f32×3)`.
2. **Positions Section (required):** `vertexCount × 3` IEEE-754 `float32` (`x, y, z` in mm, `12 B/vertex`, max `24,000,000 B`).
3. **Indices Section (required):** `triangleCount × 3` `uint32` (`i0, i1, i2`, `12 B/triangle`, max `48,000,000 B`; every index strictly `< vertexCount`).
4. **Deviation Section (optional, when `MeshAttr::Deviation` set):** `vertexCount × 1` `float32` signed surface-to-CAD distance in mm (`quiet_NaN` = no correspondence, index-aligned 1:1 with `cuda_core` welded mesh vertices; surface normals are computed client-side).

### 2.4 Header Layout, Naming Convention & Core Signatures
Per repository C++ naming rules, **single-class/struct headers use `PascalCase`** and **utilities/collections/free-function codecs/umbrellas/tests use `snake_case`**:

```text
src/shared/api/client/
├── CMakeLists.txt
├── include/svx/api/client/
│   ├── types.hpp                # Constants, versions, enums, ErrorCode, per-type payload caps
│   ├── wire.hpp                 # Explicit LE read/write helpers, ByteReader/ByteWriter, FrameHeader
│   ├── crc32c.hpp               # constexpr Castagnoli table + incremental CRC-32C + check static_assert
│   ├── auth.hpp                 # OS-free SHA-256 + RFC 2104 HMAC-SHA256 + constant-time verify
│   ├── messages.hpp             # All control/telemetry/bulk/mesh structs + WIRE_SIZE static_asserts
│   ├── codec.hpp                # Allocation-free encodeFrame/decodePayload/makeNackForHeader
│   ├── FrameReader.hpp          # Single class FrameReader (zero-heap split-stream/byte-wise parser)
│   ├── MeshStreamValidator.hpp  # Single class MeshStreamValidator (incremental caps/index/CRC check)
│   └── client_api.hpp           # Public umbrella header
└── tests/
    ├── CMakeLists.txt
    ├── .clang-tidy
    ├── test_crc32c_and_auth.cpp
    ├── test_messages_roundtrip.cpp
    ├── test_frame_reader_and_limits.cpp
    └── test_mesh_and_fuzz.cpp
```

Key C++20 signatures (zero STL heap containers, zero Qt/POSIX headers):

```cpp
namespace svx::api::client {
inline constexpr std::uint16_t API_VERSION_MAJOR{1U};
inline constexpr std::uint16_t API_VERSION_MINOR{0U};
inline constexpr std::uint16_t DEFAULT_TCP_PORT{47800U};
inline constexpr std::size_t WIRE_HEADER_SIZE{24U};
inline constexpr std::uint32_t MAX_CONTROL_PAYLOAD_BYTES{64U * 1024U};
inline constexpr std::uint32_t MAX_BULK_CHUNK_PAYLOAD_BYTES{256U * 1024U};
inline constexpr std::uint64_t MAX_EXPORT_DOWNLOAD_BYTES{256ULL * 1024U * 1024U};
inline constexpr std::uint32_t MAX_MESH_VERTICES{2'000'000U};
inline constexpr std::uint32_t MAX_MESH_TRIANGLES{4'000'000U};

[[nodiscard]] constexpr std::uint32_t crc32c(std::span<const std::byte> data) noexcept;
[[nodiscard]] constexpr std::uint32_t maxPayloadBytes(MessageType type) noexcept;
[[nodiscard]] constexpr HeaderStatus validateHeaderPreAlloc(
    const FrameHeader& hdr, std::size_t maxBufferPayloadBytes = MAX_BULK_CHUNK_PAYLOAD_BYTES) noexcept;

template <MessagePayload Msg>
[[nodiscard]] EncodeResult encodeFrame(const Msg& msg, std::uint32_t seq,
                                       std::span<std::byte> out) noexcept;

class FrameReader final {
public:
    explicit constexpr FrameReader(std::span<std::byte> payloadScratch) noexcept;
    [[nodiscard]] FeedResult feed(std::span<const std::byte> chunk) noexcept; // consumes prefix, emits NeedMore | FrameReady | Error
    constexpr void reset() noexcept;
};
} // namespace svx::api::client
```

---

## 3. Ordered Step-by-Step Implementation Plan

### Step 1 — Authoritative Spec & `PROJECT_SPEC.md` Sync (`Software Developer`)
1. Author `docs/desktop_api_spec.md` with exact byte-offset tables for the 24-byte header, CRC-32C parameters/check vector, state diagrams for `Hello`/`HelloAck` + LAN pairing + HMAC-SHA256 auth + `Controller` lease + 1 Hz `Ping`, every message layout and `maxPayloadBytes(type)` cap, bulk streaming backpressure (`SO_SNDBUF = 256 KiB`, `≤ 32 MiB` RAM cap), and `MeshDescriptor` section layouts.
2. Update `docs/PROJECT_SPEC.md` §4.3 (if any minor message/enum names are tightened for parity) and add the M3 entry to **§8.4 Architecture Change Log**.

### Step 2 — Foundational Primitives (`types.hpp`, `wire.hpp`, `crc32c.hpp`, `auth.hpp`) (`Software Developer`)
1. Implement `types.hpp` with `API_VERSION_MAJOR/MINOR`, `MessageType`, `NackReason`, `ClientRole`, `BulkKind`, `ExportFormat`, and `constexpr maxPayloadBytes(MessageType)` (returning `MAX_CONTROL_PAYLOAD_BYTES` for unknown message IDs so minor-version unknown types can be `Nack(Unsupported)`-replied while still rejecting `> 64 KiB` frames pre-allocation). Header `flags` is a `u16` and is always zero in v1.0.
2. Implement `wire.hpp` with `ByteWriter`/`ByteReader`, explicit LE `u8/u16/u32/u64/i32/f32` helpers (`std::bit_cast<std::uint32_t>(float)` with `static_assert(std::numeric_limits<float>::is_iec559)`), `FrameHeader` (`WIRE_HEADER_SIZE == 24`), `encodeHeader`, `decodeHeader`, and `validateHeaderPreAlloc`.
3. Implement `crc32c.hpp` with a `constexpr` 256-entry table and `static_assert` check `"123456789"` == `0xE3069283U`.
4. Implement `auth.hpp` with allocation-free SHA-256, RFC 2104 `computeAuthHmac`, and constant-time `verifyAuthHmac`.

### Step 3 — Message Catalogue & Codec (`messages.hpp`, `codec.hpp`) (`Software Developer`)
1. Define all v1.0 message structs (`Hello`, `HelloAck`, `PairingRequest`, `PairingResult`, `AuthResponse`, `AuthResult`, `Ping`, `Pong`, `AcquireControl`, `ReleaseControl`, `StartScan`, `AbortScan`, `HomeAll`, `SetLed`, `RunCompare`, `SubscribePreview`, `CadUploadBegin`, `MeshDownloadRequest`, `ExportRequest`, `Status`, `PreviewFrameView`, `Event`, `ScanResult`, `CompareResult`, `CadUploadResult`, `ShutdownNotice`, `Nack`, `BulkBegin`, `BulkChunkView`, `BulkEnd`, `BulkCancel`, `MeshDescriptor`) with `WIRE_SIZE` constants `static_assert`-matched against `docs/desktop_api_spec.md`.
2. Implement `codec.hpp` with `encodePayload`, `encodeFrame`, `decodePayload` (tolerating trailing additive bytes on minor-version upgrades while enforcing minimum v1.0 wire length), and version/type `evaluateIncomingFrame()` helper emitting `Nack(Incompatible)` on major mismatch and `Nack(Unsupported)` on unknown minor message IDs.
3. Encode the transfer preconditions: client-owned upload IDs and total bytes equal the matching `CadUploadBegin`, upload chunks wait for positive `CadUploadResult(AcceptedPending)`, final `BulkEnd.totalCrc32c` equals `CadUploadBegin.sourceCrc32c`, server-owned download IDs, and one active transfer per direction per connection.

### Step 4 — Zero-Heap `FrameReader`, `MeshStreamValidator` & CMake Target (`Software Developer`)
1. Implement `FrameReader.hpp`: accumulates the 24-byte header in an internal `std::array<std::byte, 24>`, runs `validateHeaderPreAlloc()` on byte 24 **before** touching `payloadScratch`, copies `payloadLen` bytes into `payloadScratch`, verifies `crc32c` before returning `FrameView`, and follows the normative §10 keep/close action.
2. Implement `MeshStreamValidator.hpp`: incrementally validates `MeshDescriptor` (`vertexCount <= 2M`, `triangleCount <= 4M`, finite bbox, valid `attributeMask`), verifies `BulkBegin.totalBytes == 48 + 12V + 12T + (Deviation ? 4V : 0)`, streams arbitrary-sized `BulkChunk` slices across section boundaries without heap allocation, verifies every triangle index `< vertexCount` and finite positions, preserves only quiet-NaN deviations, and verifies `BulkEnd.totalCrc32c` + exact expected byte count.
3. Add `client_api.hpp`, remove `src/shared/api/client/include/desktop_api_placeholder.hpp`, and update `src/shared/api/client/CMakeLists.txt` `INTERFACE` sources.

### Step 5 — Cross-Domain Consumer Compilation Checks (`Software Developer`)
1. Update any existing consumer include/smoke test in `src/apps/client/` (Qt-free core) and `src/firmware/scanner/` so both targets include `<svx/api/client/client_api.hpp>` and assert `API_VERSION_MAJOR == 1U && API_VERSION_MINOR == 0U` under `-Werror`.

### Step 6 — Comprehensive Unit, Allocation & Fuzz Test Suite (`Software Tester`)
Replace `test_client_api_smoke.cpp` in `src/shared/api/client/tests/` with four focused test binaries/suites registered via `ctest`:
1. **`test_crc32c_and_auth.cpp`:** CRC-32C `"123456789"` → `0xE3069283`, empty/incremental chunking, single-bit flips; RFC 4231 HMAC-SHA256 vectors; `AuthResponse` success and nonce/version/secret tamper rejection.
2. **`test_messages_roundtrip.cpp`:** Golden wire-size `static_assert`s and round-trip encode/decode of **every** v1.0 message type (including boundary float/`NaN` values, `PreviewFrameView`, and `BulkChunkView`).
3. **`test_frame_reader_and_limits.cpp`:**
   * Byte-wise (`1 B`/call), prime-chunk (`7 B`, `13 B`, `1024 B`), and multi-frame coalesced `FrameReader` feeding.
   * Scoped global `operator new` / `operator new[]` allocation-counter fixture asserting **`allocCount == 0`** while feeding bad magic, major version 2, non-zero `flags`, `payloadLen = 0xFFFFFFFFU`, `payloadLen > maxPayloadBytes(msgType)`, and bad `crc32c`.
   * Version & minor-extensibility matrix: `versionMajor = 2` → `Nack(Incompatible)`; unknown `MessageType = 0x00FE` (`<= 64 KiB`) → `Nack(Unsupported)`; known message with 8 extra trailing minor bytes decodes v1.0 fields cleanly.
4. **`test_mesh_and_fuzz.cpp`:**
   * Mesh boundary tests: `2,000,000` vertices / `4,000,000` triangles accepted in header validation; `2,000,001` vertices or `4,000,001` triangles rejected; triangle index `== vertexCount` or `UINT32_MAX` rejected mid-stream; `quiet_NaN` deviation preserved; `BulkEnd.totalCrc32c` mismatch rejected.
   * Deterministic PRNG stream/frame fuzzer (`≥ 250,000` mutated/random byte streams fed into `FrameReader` + `decodePayload` + `MeshStreamValidator` with allocation counter active): zero crashes, zero heap allocations, zero false CRC acceptances.

### Step 7 — Full DevContainer Verification Sweep (`Software Developer` & `Software Tester`)
Execute all verification gates inside `./scripts/devcontainer.sh run`:
```bash
./scripts/devcontainer.sh run ./scripts/format.sh --check
./scripts/devcontainer.sh run ./scripts/check_boundaries.sh
./scripts/devcontainer.sh run cmake --preset client-debug && ./scripts/devcontainer.sh run cmake --build --preset client-debug && ./scripts/devcontainer.sh run ctest --preset client-debug --output-on-failure
./scripts/devcontainer.sh run cmake --preset client-release && ./scripts/devcontainer.sh run cmake --build --preset client-release && ./scripts/devcontainer.sh run ctest --preset client-release --output-on-failure
./scripts/devcontainer.sh run cmake --preset scanner-desktop-debug && ./scripts/devcontainer.sh run cmake --build --preset scanner-desktop-debug && ./scripts/devcontainer.sh run ctest --preset scanner-desktop-debug --output-on-failure
./scripts/devcontainer.sh run cmake --preset scanner-desktop-release && ./scripts/devcontainer.sh run cmake --build --preset scanner-desktop-release && ./scripts/devcontainer.sh run ctest --preset scanner-desktop-release --output-on-failure
./scripts/devcontainer.sh run cmake --preset tools && ./scripts/devcontainer.sh run cmake --build --preset tools
./scripts/devcontainer.sh run python3 ./scripts/run_clang_tidy.py --host-only
```

---

## 4. Exit-Criteria Traceability Matrix

| # | Milestone 3 Exit Criterion (`docs/PROJECT_SPEC.md` §7) | Step(s) | Automated Test / Gate | Presets / Scripts Verified |
| :-: | :--- | :---: | :--- | :--- |
| **1** | `docs/desktop_api_spec.md` covers port `47800`, 24-byte LE header, type IDs & per-type caps, CRC-32C, `Hello`/`HelloAck` major/minor + `authNonce`, `Nack` codes, pairing/HMAC challenge, lease, ping, bulk, and mesh format; `static_assert`ed sizes match spec tables. | 1, 2, 3 | `ClientApiMessages.WireSizesMatchSpec` (`static_assert` + runtime checks) | `client-debug`, `scanner-desktop-debug`, PR spec parity review |
| **2** | `client-debug` passes headless tests **without a Qt SDK**, and the same tests pass in `scanner-desktop-debug` (GCC 11+). | 4, 5, 6, 7 | All `client-api-*` `ctest` targets | `client-{debug,release}` (Qt-free container), `scanner-desktop-{debug,release}` |
| **3** | CRC-32C `"123456789"` → `0xE3069283`. | 2, 6 | `ClientApiCrc32c.CheckValue123456789` + compile-time `static_assert` | `client-debug`, `scanner-desktop-debug` |
| **4** | Round-trip serialization/deserialization of every message type. | 3, 6 | `ClientApiMessages.AllMessagesRoundTrip` | `client-debug`, `scanner-desktop-debug` |
| **5** | Byte-wise and split-stream `FrameReader` feeding. | 4, 6 | `ClientApiFrameReader.ByteWiseAndSplitStreamFeeding` & `CoalescedMultiFrameStream` | `client-debug`, `scanner-desktop-debug` |
| **6** | Bad magic/version/CRC and oversized frames rejected **before** any allocation (allocation-counting test). | 4, 6 | `ClientApiFrameReader.RejectsInvalidAndOversizedFramesWithZeroAllocations` | `client-{debug,release}`, `scanner-desktop-{debug,release}` |
| **7** | Major mismatch → `Nack(Incompatible)` and unknown minor type → `Nack(Unsupported)`. | 3, 6 | `ClientApiVersioning.MajorMismatchProducesIncompatibleNack` & `UnknownTypeProducesUnsupportedNack` | `client-debug`, `scanner-desktop-debug` |
| **8** | Mesh caps (`≤ 2 M` vertices / `≤ 4 M` triangles) and triangle index-range (`< vertexCount`) validation. | 4, 6 | `ClientApiMesh.EnforcesVertexAndTriangleCaps` & `RejectsOutOfRangeTriangleIndexAcrossChunkSplits` | `client-debug`, `scanner-desktop-debug` |
| **9** | Decoupling grep gates, formatting, and `clang-tidy` (`custom-style.so`) are completely clean. | 5, 7 | `check_boundaries.sh` (all four §6 grep gates), `format.sh --check`, `run_clang_tidy.py --host-only` | DevContainer CI suite |

---

## 5. Risks & Mitigations

1. **GoogleTest Internal Allocations Polluting Zero-Allocation Assertions:**
   * *Risk:* `ASSERT_*`/`EXPECT_*` failure-message formatting or test-fixture setup may allocate before/after the codec call.
   * *Mitigation:* Arm a thread-local allocation counter strictly inside a narrow `ScopedZeroAllocGuard` around `FrameReader::feed()` / `decodePayload()`, record counts into plain booleans/integers, disarm the guard, and run GoogleTest `EXPECT_EQ(0U, allocs)` outside the guard (skipping `operator new` override only under `#if defined(__SANITIZE_ADDRESS__)` if ASan interceptors conflict, while running uninstrumented Debug/Release in CI).
2. **IEEE-754 `NaN` Bit-Pattern Comparison in Deviation Round-Trips:**
   * *Risk:* `NaN != NaN` breaks naive `EXPECT_FLOAT_EQ` round-trip tests on uncorresponded mesh deviation vertices.
   * *Mitigation:* Serialize floats via `std::bit_cast<std::uint32_t>` and validate `std::isnan(dev)` explicitly in `test_messages_roundtrip.cpp` and `test_mesh_and_fuzz.cpp`.
3. **Chunk Boundaries Splitting 12-Byte Vertex/Triangle Records During Bulk Streaming:**
   * *Risk:* TCP/bulk chunks are arbitrary byte slices and need not align to `12 B` `f32×3` or `u32×3` element boundaries.
   * *Mitigation:* `MeshStreamValidator` maintains a fixed `12-byte` carry buffer on the stack so arbitrary `1 B`-split chunks validate every float and triangle index (`< vertexCount`) with zero heap buffering.
