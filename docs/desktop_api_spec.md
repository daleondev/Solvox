# Solvox Desktop Client ↔ Jetson TCP API Specification

> **Contract:** `svx::api::client`
> **API version:** 1.0
> **Status:** Milestone 3 contract baseline
> **Endpoints:** Native Solvox Desktop Client ↔ Scanner Application on Jetson

This is the authoritative byte-level specification for Milestone 3. Both
endpoints shall serialize bytes explicitly from the definitions below. A wire
buffer is never an in-memory C/C++ structure.

## 1. Transport and Serialization Rules

The scanner listens for ordinary TCP on port **`47800`**. The desktop client
uses `192.168.55.1` on the `USB0`/`sxbr0` link or `solvox.local` on trusted
GbE/LAN. Port 47800 is not intended to be exposed to the Internet. TLS and PKI
are out of scope for v1.0.

TCP is a byte stream: a read can contain part of a frame, one frame, or many
frames. The receiver preserves framing state across reads. The connection is
full duplex, but at most one logical request/response correlation is required
by the header `seq`; independent asynchronous server messages may interleave.

All multi-byte integers are explicitly little-endian. Signed integers use
two's-complement representation; `f32` uses IEEE-754 binary32 and is encoded
from its 32-bit bit pattern, little-endian. Text is UTF-8 for fields that name
it, otherwise ASCII and NUL padded as stated below. Reserved bytes must be
zero. `#pragma pack`, packed wire structures, typed aliases into byte buffers,
and `reinterpret_cast`/`memcpy` overlays are prohibited.

The shared codec is header-only C++20, Qt-free, OS-free, exception-free,
RTTI-free, and performs no heap allocation internally.

## 2. Frame Format

Every frame is:

```text
+----------------------+---------------------------+
| 24-byte LE header    | payload_len payload bytes |
+----------------------+---------------------------+
```

### 2.1 Exact 24-Byte Header

| Offset | Size | C++ wire type | Field | Validation |
| :--- | ---: | :--- | :--- | :--- |
| `0..3` | 4 | `char[4]` | `magic` | Exact bytes `53 56 58 44` (`"SVXD"`) |
| `4..5` | 2 | `u16 LE` | `version_major` | `API_VERSION_MAJOR = 1` |
| `6..7` | 2 | `u16 LE` | `version_minor` | v1.0 sends `0`; additive minor versions are discussed in §5 |
| `8..9` | 2 | `u16 LE` | `msg_type` | `MessageType` from §6 |
| `10..11` | 2 | `u16 LE` | `flags` | `0` in v1.0; non-zero rejects as `InvalidPayload` |
| `12..15` | 4 | `u32 LE` | `payload_len` | Exact number of following bytes; checked against the type cap |
| `16..19` | 4 | `u32 LE` | `seq` | Sender sequence/correlation value; wraps modulo 2³² |
| `20..23` | 4 | `u32 LE` | `crc32c` | CRC-32C of `payload_len` payload bytes, stored LE |

The normative assertion is:

```text
sizeof(FrameHeader) == WIRE_HEADER_SIZE == 24
offset(magic)=0, version_major=4, version_minor=6, msg_type=8, flags=10,
payload_len=12, seq=16, crc32c=20
```

Offsets, not C++ struct layout or padding, determine the wire contract.

### 2.2 CRC-32C (Castagnoli)

| Parameter | Normative value |
| :--- | :--- |
| Width | 32 bits |
| Name/polynomial (normal) | CRC-32C, `0x1EDC6F41` |
| Reflected polynomial | `0x82F63B78` |
| Initial register | `0xFFFFFFFF` |
| Input reflection (`RefIn`) | true |
| Output reflection (`RefOut`) | true |
| XOR output (`XorOut`) | `0xFFFFFFFF` |
| Bytes covered | Exactly `payload[0..payload_len-1]` |
| Storage | Header `crc32c` as `u32` little-endian |
| Empty payload check | CRC(`[]`) = `0x00000000` |
| Standard check | CRC(ASCII `"123456789"`) = `0xE3069283` |

The header bytes are **not** covered. The receiver validates the header fields
needed to bound the receive before waiting for or copying payload. A known
empty payload has `payload_len = 0` and `crc32c = 0`.

Reference reflected pseudocode:

```text
crc = 0xFFFFFFFF
for each payload byte b:
    crc ^= b
    repeat 8:
        crc = (crc >> 1) XOR (0x82F63B78 if crc & 1 else 0)
return crc XOR 0xFFFFFFFF
```

## 3. Limits and Pre-Allocation Validation

| Constant | v1.0 limit |
| :--- | ---: |
| `MAX_CONTROL_PAYLOAD_BYTES` | 65,536 B (64 KiB) |
| `MAX_BULK_CHUNK_PAYLOAD_BYTES` | 262,144 B (256 KiB) |
| `MAX_DESKTOP_LINK_BUFFER_BYTES` | 33,554,432 B (32 MiB) |
| `MAX_TCP_SESSIONS` | 4 |
| `MAX_CAD_UPLOAD_BYTES` | 104,857,600 B (100 MiB) |
| `MAX_EXPORT_DOWNLOAD_BYTES` | 268,435,456 B (256 MiB) |
| `MAX_MESH_VERTICES` | 2,000,000 |
| `MAX_MESH_TRIANGLES` | 4,000,000 |

`maxPayloadBytes(MessageType)` is a total payload cap, including a chunk's
16-byte `BulkChunk` prefix. The receiver applies it at header validation, by
byte 24 and before payload scratch is selected, reserved, or allocated. The
shared library never performs allocation; an endpoint also shall not allocate
based on an unvalidated length.

An unknown v1.0 message type has the conservative
`MAX_CONTROL_PAYLOAD_BYTES` cap solely so a minor-version peer can receive and
frame it safely. Known types use the tighter table cap in §6.

## 4. Transport Session, Pairing, and Authentication

### 4.1 Trust Classes

`HelloAck` reports one of two trust classes:

The server classifies every accepted connection from the socket's **local
destination IP address** (`getsockname`), never from the peer IP, a client
field, a sim-only flag, or DNS. The local address is compared with configured
`--trust-cidr <cidr>=usb|lan` rules using longest-prefix match. Production
defaults to `192.168.55.0/24=usb`; all unmatched production local addresses are
LAN. The SIL supplies `127.0.0.1/32=usb` and `127.0.0.2/32=lan`.

* **USB**: `authRequired = 0`; after `Hello`/`HelloAck` the session is
  authenticated immediately as `Observer`.
* **LAN**: `authRequired = 1`; the connection remains unauthenticated until
  physical-presence pairing or subsequent HMAC authentication.

An unauthenticated LAN connection may send only `Hello`, `PairingRequest`,
`AuthResponse`, and `Ping`; it may receive only `HelloAck`, `PairingResult`,
`AuthResult`, `Pong`, `ShutdownNotice`, and `Nack`. All other traffic is
`Unauthorized`.

### 4.2 First-Time Physical Pairing

The LAN client sends `PairingRequest` after `HelloAck`. The scanner displays a
bounded-time request on the STM32 OLED UI and requires a local rotary/button
acceptance. The scanner maintains one device-wide 128-bit pairing secret, not a per-client
secret. A physically approved re-pair or factory reset rotates it and revokes
every previous client; otherwise the secret persists across scanner restarts.
The scanner stores it in its root/service-owned persistent `/data` state,
mode-limited to the scanner service and never in logs or exports. No
`pairingId` crosses the v1.0 wire. A `PairingResult(Approved)` contains the
new secret once and transitions that current connection directly to
`Authenticated/Observer`; it does **not** require an `AuthResponse` on the same
connection. Future connections authenticate with the current nonce and secret.
Rejection or timeout never grants a lease or control authority.

`PairingResult` transmits the secret in cleartext over the trusted local LAN.
This is an accepted v1.0 risk under the no-TLS policy; port 47800 must never be
Internet-exposed. The scanner shall never transmit the secret in any later
message.

### 4.3 Subsequent HMAC-SHA256 Authentication

Every LAN `HelloAck` contains a fresh 128-bit cryptographically random
`authNonce`. The client chooses a fresh 128-bit `clientNonce` and computes:

```text
authMessage =
    ASCII("SVXD-AUTH-v1")
 || server.authNonce[16]
 || clientNonce[16]
 || clientHeader.version_major (u16 LE)
 || clientHeader.version_minor (u16 LE)
 || serverHeader.version_major (u16 LE)
 || serverHeader.version_minor (u16 LE)

hmacSha256 = HMAC-SHA256(pairingSecret[16], authMessage)
```

`AuthResponse` carries `clientNonce` and the 32-byte tag. The scanner performs
constant-time tag verification and sends `AuthResult`. On failure, it sends
`AuthResult(authenticated=0)`, remains unauthenticated, and rate-limits a
maximum of three attempts in the connection. The third result is sent before
the connection is closed; a valid attempt transitions directly to
`Authenticated/Observer`.
The secret is the HMAC key and is never included in `authMessage`.

The initial v1.0 endpoint version tuple is exactly `1.0`. The client and server
major/minor values are carried in every frame header and included in the
authentication transcript.

## 5. Versioning and `Nack`

Each endpoint supports header `version_major = 1`.

1. A `Hello` whose header major differs from `1` receives
   `Nack(Incompatible)` and the connection is closed after the reply. Its
   payload is not decoded and therefore need not be buffered. Non-`Hello`
   major-version mismatches follow the corresponding §10.1 error actions.
2. A higher minor version remains wire-compatible. An unknown `msg_type` whose
   payload is within the 64 KiB unknown-type cap is framed and CRC-checked,
   receives `Nack(Unsupported)`, and does not by itself close the session.
3. For a known v1.0 type, trailing payload bytes beyond that v1.0 structure are
   ignored as additive minor-version data, but only when the total length is
   within the per-type cap. Required bytes remain normative.
4. `Nack.requestSeq` identifies the rejected frame's `seq`.

All `NackReason` values are `u16`:

| Value | Name | Meaning |
| ---: | :--- | :--- |
| `0x0001` | `Incompatible` | API major cannot interoperate |
| `0x0002` | `Unsupported` | Unknown minor-version message or feature |
| `0x0003` | `Unauthorized` | Authentication required or failed |
| `0x0004` | `LeaseRequired` | Caller is not the `Controller` |
| `0x0005` | `LeaseHeld` | Another connection owns the exclusive lease |
| `0x0006` | `InvalidPayload` | Length, enum, reserved field, range, or semantic failure |
| `0x0007` | `InvalidState` | Request is not valid in the current session/operation state |
| `0x0008` | `Busy` | Device is already executing a conflicting operation |
| `0x0009` | `ResourceLimit` | Session, memory, stream, or count limit exceeded |
| `0x000A` | `TransferCrcMismatch` | Bulk `totalCrc32c` or transfer byte count mismatch |
| `0x000B` | `NotFound` | Referenced mesh/CAD/export object does not exist |

## 6. Message Catalogue and Payload Caps

“Canonical size” is the v1.0 payload size. A fixed known message may contain
trailing additive bytes up to **Cap**; it must contain at least canonical size.
Unless stated otherwise, offsets below are relative to payload byte zero.

| ID | Message | Direction | Canonical / Cap | Purpose |
| :--- | :--- | :--- | :--- | :--- |
| `0x0001` | `Hello` | PC → server | 40 B / 64 B | Start API session |
| `0x0002` | `HelloAck` | server → PC | 32 B / 64 B | Trust class, session, challenge |
| `0x0003` | `PairingRequest` | PC → server | 36 B / 96 B | Request physical LAN pairing |
| `0x0004` | `PairingResult` | server → PC | 24 B / 32 B | Pairing decision and one-time secret |
| `0x0005` | `AuthResponse` | PC → server | 48 B / 64 B | LAN HMAC response |
| `0x0006` | `AuthResult` | server → PC | 8 B / 16 B | Authentication result |
| `0x0007` | `Ping` | PC → server | 8 B / 8 B | 1 Hz keepalive |
| `0x0008` | `Pong` | server → PC | 8 B / 8 B | Keepalive echo |
| `0x0009` | `AcquireControl` | PC → server | 8 B / 8 B | Request exclusive controller lease |
| `0x000A` | `ReleaseControl` | PC → server | 8 B / 8 B | Release lease |
| `0x000B` | `Nack` | either | 12 B / 64 B | Deterministic rejection |
| `0x000C` | `ShutdownNotice` | server → PC | 16 B / 16 B | Scanner/Jetson orderly shutdown |
| `0x0010` | `StartScan` | PC → server | 32 B / 64 B | Start scan with fixed parameters |
| `0x0011` | `AbortScan` | PC → server | 8 B / 8 B | Abort active scan |
| `0x0012` | `HomeAll` | PC → server | 8 B / 8 B | Home scanner axes |
| `0x0013` | `SetLed` | PC → server | 8 B / 8 B | Set illumination |
| `0x0014` | `RunCompare` | PC → server | 16 B / 32 B | Compare mesh and CAD IDs |
| `0x0015` | `SubscribePreview` | PC → server | 16 B / 16 B | Preview subscription |
| `0x0016` | `CadUploadBegin` | PC → server | 32 B / 128 B | Declare CAD upload |
| `0x0017` | `MeshDownloadRequest` | PC → server | 16 B / 32 B | Request indexed mesh stream |
| `0x0018` | `ExportRequest` | PC → server | 16 B / 32 B | Request server export |
| `0x0030` | `Status` | server → PC | 64 B / 128 B | Device/operation state |
| `0x0031` | `PreviewFrame` | server → PC | 8 B + JPEG / 256 KiB | Preview JPEG |
| `0x0032` | `Event` | server → PC | 64 B / 128 B | Typed asynchronous event |
| `0x0033` | `ScanResult` | server → PC | 32 B / 64 B | Completed/failed scan |
| `0x0034` | `CompareResult` | server → PC | 48 B / 96 B | Deviation statistics |
| `0x0035` | `CadUploadResult` | server → PC | 24 B / 64 B | Upload persistence outcome |
| `0x0040` | `BulkBegin` | either | 24 B / 128 B | Declare bounded transfer |
| `0x0041` | `BulkChunk` | either | 16 B + data / 256 KiB | One data chunk |
| `0x0042` | `BulkEnd` | either | 16 B / 16 B | Final byte count and CRC |
| `0x0043` | `BulkCancel` | either | 16 B / 16 B | Cancel a transfer |

### 6.1 Session and Authentication Payloads

| Message | Exact v1.0 payload layout (offset/type/field) |
| :--- | :--- |
| `Hello` (40 B) | `0..3 u32 capabilities`; `4..7 u32 reserved=0`; `8..39 UTF-8 client name`, NUL padded, at least one visible UTF-8 byte |
| `HelloAck` (32 B) | `0 u8 authRequired`; `1 u8 trustClass` (`1=Usb`, `2=Lan`); `2..3 u16 reserved`; `4..11 u64 sessionId`; `12..27 bytes authNonce` (zero for USB); `28..31 u32 keepaliveTimeoutMs` (`5000`) |
| `PairingRequest` (36 B) | `0..3 u32 displayCodeId`; `4..35 UTF-8 client label`, NUL padded |
| `PairingResult` (24 B) | `0..3 u32 displayCodeId`; `4 u8 approved` (`0/1`); `5..7 reserved`; `8..23 pairingSecret`; secret is zero unless approved |
| `AuthResponse` (48 B) | `0..15 clientNonce`; `16..47 hmacSha256` |
| `AuthResult` (8 B) | `0 u8 authenticated`; `1 u8 role` (`1=Observer`, `2=Controller`); `2..3 reserved`; `4..7 u32 sessionTimeoutMs` |
| `Ping` / `Pong` (8 B) | `0..7 u64 senderMonotonicMs`; `Pong` echoes the corresponding value |
| `AcquireControl` (8 B) | `0..3 u32 requestedLeaseMs`; `4..7 u32 flags=0` |
| `ReleaseControl` (8 B) | `0..3 u32 leaseId`; `4..7 u32 reason=0` |
| `Nack` (12 B) | `0..1 NackReason(u16)`; `2..3 rejectedMsgType(u16)`; `4..7 requestSeq(u32)`; `8..11 detail(u32)` |
| `ShutdownNotice` (16 B) | `0..3 u32 reason`; `4..7 u32 graceMs`; `8..15 u64 deadlineMonotonicMs` |

### 6.2 Scanner Control Payloads

| Message | Exact v1.0 payload layout |
| :--- | :--- |
| `StartScan` (32 B) | `0..7 u64 scanId`; `8..9 u16 scanMode`; `10..11 u16 requestedViews`; `12..13 u16 settleMs`; `14..15 u16 flags=0`; `16..19 i32 turntableStartMdeg`; `20..23 i32 turntableEndMdeg`; `24..27 i32 tiltStartMdeg`; `28..31 i32 tiltEndMdeg` |
| `AbortScan` (8 B) | `0..7 u64 scanId` |
| `HomeAll` (8 B) | `0..3 u32 timeoutMs`; `4..7 u32 flags=0` |
| `SetLed` (8 B) | `0..3 u32 pwmPermille` (`0..1000`); `4..7 u32 flags=0` |
| `RunCompare` (16 B) | `0..7 u64 meshId`; `8..15 u64 cadId` |
| `SubscribePreview` (16 B) | `0..3 u32 enabled`; `4..7 u32 maxFps`; `8..11 u32 jpegQuality`; `12..15 u32 flags=0` |
| `CadUploadBegin` (32 B) | `0..3 u32 transferId`; `4..7 u32 flags=0`; `8..15 u64 totalBytes` (`≤100 MiB`); `16..19 u32 sourceCrc32c`; `20..23 u32 fileExtension` (`1=STL` only); `24..31 u64 reserved=0` |
| `MeshDownloadRequest` (16 B) | `0..7 u64 meshId`; `8..11 u32 requestedAttributes`; `12..15 u32 flags=0` |
| `ExportRequest` (16 B) | `0..7 u64 objectId`; `8..11 u32 exportFormat` (`1=STL`, `2=OBJ`, `3=PLY`); `12 u8 withDeviation`; `13..15 reserved=0` |

For `StartScan`, `requestedViews` is 1–720, `settleMs` is 0–10,000, turntable
start/end are each -360000 through +720000 millidegrees, and tilt start/end are
each -45000 through +90000 millidegrees. `scanMode` is `1=Precision` or
`2=Extended`; other values are invalid. `SubscribePreview.enabled` is 0 or 1,
`maxFps` is 1–5, and `jpegQuality` is 1–100.

### 6.3 Device-to-PC Payloads

| Message | v1.0 layout or variable rule |
| :--- | :--- |
| `Status` (64 B) | `0..3 u32 state`; `4..7 u32 faultFlags`; `8..15 u64 scanId`; `16..19 i32 turntableMdeg`; `20..23 i32 tiltMdeg`; `24..27 u32 completedViews`; `28..31 u32 totalViews`; `32..35 u32 progressPermille`; `36..47 bytes currentOperation` (NUL-ASCII); `48..55 u64 uptimeMs`; `56..59 u32 leaseOwner`; `60..63 u32 reserved=0` |
| `PreviewFrame` | `0..3 u32 frameId`; `4..7 u32 jpegBytes`; bytes `8..` are exactly `jpegBytes` JPEG bytes; no padding |
| `Event` (64 B) | `0..3 u32 eventCode`; `4..7 u32 severity`; `8..15 u64 relatedObjectId`; `16..23 u64 timestampMs`; `24..31 i64 detail`; `32..63 bytes text` (NUL-ASCII) |
| `ScanResult` (32 B) | `0..7 u64 scanId`; `8..15 u64 meshId`; `16..19 u32 outcome`; `20..23 u32 vertexCount`; `24..27 u32 triangleCount`; `28..31 u32 reserved=0` |
| `CompareResult` (48 B) | `0..7 u64 meshId`; `8..15 u64 cadId`; `16..19 f32 minMm`; `20..23 f32 maxMm`; `24..27 f32 meanMm`; `28..31 f32 rmsMm`; `32..35 f32 standardDeviationMm`; `36..39 u32 correspondences`; `40..47 u64 reserved=0` |
| `CadUploadResult` (24 B) | `0..3 u32 transferId`; `4..7 u32 outcome` (`1=AcceptedPending`, `2=Complete`, `3=Failed`); `8..15 u64 cadId` (`0` until complete); `16..19 u32 bytesAccepted`; `20..23 u32 reserved=0` |

Attribute bits: bit 0 `Positions`, bit 1 `Indices`, bit 2 `Deviation`; other bits
are zero. A mesh request without bits 0 and 1 is invalid.
For `PreviewFrame`, `payload_len` must equal exactly `8 + jpegBytes`. The JPEG
bytes are opaque and are capped by the per-type total limit.

## 7. Control Lease and Keepalive

A connection advances:

```text
Connected -> HelloAcked -> Paired/Authenticated -> Observer
                                  |
                     AcquireControl granted
                                  v
                              Controller
```

USB sessions still use `Hello`/`HelloAck`, but enter `Observer` without the
pairing/auth state. At most one authenticated session may be `Controller`.
The 32-bit `leaseId` is the low 32 bits of the server-assigned `sessionId`.
It is non-zero and unique among all live sessions; zero in `Status.leaseOwner`
means no controller exists.
After a successful `AcquireControl` or `ReleaseControl`, the server emits a
`Status` whose `leaseOwner` is that lease ID or zero, respectively.
An `AcquireControl` from the current lease holder renews that holder's lease;
it neither transfers ownership nor creates a new `leaseId`.
Scanner control operations return `LeaseRequired` from an `Observer`,
`LeaseHeld` when a different session owns the lease, and `Unauthorized` before
authentication. `ReleaseControl`, disconnect, authentication failure, or the
5,000 ms inactivity timeout releases the lease immediately. A lease is never a
safety authority: lease expiry during an active scan does not abort that scan,
client loss does not stop the STM32 heartbeat, and physical E-stop plus STM32
watchdog/heartbeat protection remain authoritative.

The PC sends `Ping` nominally every 1,000 ms and the server echoes with `Pong`.
Any valid received frame refreshes the desktop session deadline. Absence of
valid traffic for 5,000 ms drops the TCP session, lease, and uncompleted
transfers. A bad-magic, bad-CRC, or invalid frame is not valid traffic.
`requestedLeaseMs` is an application lease lifetime in the inclusive range
1..5,000 ms; it does not extend the inactivity deadline. The lease expires at
the earlier of its requested deadline and five seconds after the last valid
connection traffic.

## 8. Bounded Bulk Streaming

`BulkBegin` declares a transfer; `BulkChunk` carries ordered bytes;
`BulkEnd` verifies the logical byte stream; `BulkCancel` terminates it:

```text
BulkBegin -> BulkChunk* -> BulkEnd
     \--------------------> BulkCancel
```

Payloads:

* `BulkBegin` (24 B): `0..3 u32 transferId`; `4..5 u16 bulkKind`
  (`1=CadUpload`, `2=MeshDownload`, `3=ExportDownload`); `6..7 u16 flags`;
  `8..15 u64 totalBytes`; `16..19 u32 metadataLength`; `20..23 u32 reserved=0`.
  `flags` is zero in v1.0. Exactly `metadataLength` trailing bytes may follow,
  so `payload_len = 24 + metadataLength`; the total remains within the 128 B cap.
  `totalBytes` is mandatory and cannot exceed the applicable kind limit.
* `BulkChunk` (16 B + data): `0..3 u32 transferId`; `4..11 u64 offset`;
  `12..15 u32 chunkBytes`; then exactly `chunkBytes` bytes. Total payload is
  at most 256 KiB; chunks for one transfer are contiguous (`next offset ==
  previous offset + chunkBytes`) and cannot overlap.
* `BulkEnd` (16 B): `0..3 u32 transferId`; `4..11 u64 totalBytes`;
  `12..15 u32 totalCrc32c` over every logical transfer byte in order.
* `BulkCancel` (16 B): `0..3 u32 transferId`; `4..7 u32 reason`;
  `8..15 u64 bytesAccepted`.

The endpoint never buffers an entire transfer. It writes chunks only when the
socket is writable, constrains TCP send buffering to `SO_SNDBUF = 256 KiB`,
and limits total per-connection plus aggregate `desktop_link` streaming state
to **32 MiB**. Control, keepalive, and small telemetry frames have priority
between chunks. CAD uploads stream directly to NVMe and stop at 100 MiB. Mesh
and export logical sizes derive from the format/caps below. A chunk, transfer,
or total-link cap failure produces the applicable `Nack(ResourceLimit)` or
`TransferCrcMismatch`.

`bulkKind` direction is semantically checked: `CadUpload` is PC → server;
`MeshDownload` and `ExportDownload` are server → PC.

Transfer ownership is directional: the client assigns non-zero `transferId`
values for `CadUpload`; the server assigns non-zero values for
`MeshDownload` and `ExportDownload`. An ID is unique among live transfers and
is not reused until that transfer receives `BulkEnd` or `BulkCancel`. Each
connection permits at most one active upload and one active download (therefore
at most two active transfers). `MAX_TCP_SESSIONS = 4`; a fifth concurrent TCP
connection is closed immediately at accept with no reply, bounding state and
the 32 MiB server budget.

`CadUploadBegin.transferId` must equal the following
`BulkBegin(CadUpload).transferId`. The client must wait until the server sends
`CadUploadResult(AcceptedPending)` for that ID before sending `BulkBegin`;
rejection uses `Nack` and must not be followed by a stream.
`CadUploadBegin.totalBytes` must equal `BulkBegin.totalBytes`, and
`CadUploadBegin.sourceCrc32c` must equal `BulkEnd.totalCrc32c`; mismatch is a
`Nack(TransferCrcMismatch)` for the CRC or `Nack(InvalidPayload)` for the byte
count. `totalBytes` is limited to 100 MiB for `CadUpload`, 80,000,048 B maximum
for `MeshDownload`, and 256 MiB for `ExportDownload`.

For a `MeshDownload`, the sender knows the `MeshDescriptor` before
`BulkBegin`. It shall set:

```text
totalBytes = 48 + 12 * vertexCount + 12 * triangleCount
           + (Deviation bit ? 4 * vertexCount : 0)
```

The formula is checked before reserving stream buffers. The receiver checks it
immediately after decoding the 48-byte descriptor and before dispatching or
allocating for any remaining section.

## 9. Mesh and Deviation Transfer

A `BulkKind::MeshDownload` logical stream is a `MeshDescriptor` followed by
required contiguous sections:

```text
MeshDescriptor || positions || triangle indices || optional deviations
```

### 9.1 `MeshDescriptor` (48 B)

| Offset | Size/type | Field |
| :--- | :--- | :--- |
| `0..7` | `u64 LE` | `meshId` |
| `8..11` | `u32 LE` | `vertexCount`, `0..2,000,000` |
| `12..15` | `u32 LE` | `triangleCount`, `0..4,000,000` |
| `16..19` | `u32 LE` | `attributeMask` (`1=Positions`, `2=Indices`, `4=Deviation`) |
| `20..23` | `u32 LE` | `reserved=0` |
| `24..35` | `f32 LE × 3` | `bboxMinMm` (`x,y,z`) |
| `36..47` | `f32 LE × 3` | `bboxMaxMm` (`x,y,z`) |

The mask must include positions and indices; unknown mask bits are invalid.
Each bbox component is finite and each maximum is at least its minimum. If
`vertexCount == 0`, `triangleCount` must also be zero, both bbox vectors must
be exactly `[0.0, 0.0, 0.0]`, and deviation, if requested, is empty.

### 9.2 Sections

1. **Positions:** exactly `vertexCount × 3` `f32` values in millimetres,
   ordered `x,y,z` per vertex. Each value must be finite. Maximum section size
   is 24,000,000 B.
2. **Indices:** exactly `triangleCount × 3` `u32` values, ordered
   `i0,i1,i2` per triangle. Every index must be strictly less than
   `vertexCount`. Maximum section size is 48,000,000 B.
3. **Deviation (optional):** if attribute bit 2 is set, exactly
   `vertexCount` signed `f32` surface-to-CAD distances in millimetres. A
   quiet `NaN` means no correspondence; finite values retain sign and vertex
   order. `+Inf`, `-Inf`, signaling NaN, and any non-quiet NaN encoding are
   invalid. Maximum section size is 8,000,000 B.

Deviation index `i` is aligned with position/mesh vertex `i`. The scanner maps
the `cuda_core` welded-mesh/index-aligned deviation without remapping.
Per-vertex normals are not transmitted; the client computes them.

Validation is incremental across arbitrary `BulkChunk` boundaries. The stream
parser may retain at most one partial field/record, checks every triangle index
as it becomes available, requires the exact declared section length, and
verifies `BulkEnd.totalCrc32c`. The upper logical mesh stream size (48 + 24 MB
+ 48 MB + 8 MB = 80,000,048 B) is checked without allocating that amount.

## 10. Deterministic Decode and Allocation-Safety Order

On every incoming frame, validation order is:

1. Accumulate exactly 24 header bytes.
2. Validate `magic == "SVXD"`.
3. Validate `version_major` and determine the required `Incompatible` path.
4. Validate `flags == 0`.
5. Use `msg_type` to determine `maxPayloadBytes(type)`, using the 64 KiB
   unknown-type cap, and validate `payload_len` and the caller's existing
   scratch capacity.
6. Only after steps 1–5 may the receiver consume/copy payload into the
   fixed/caller-supplied capacity.
7. Compute CRC-32C and compare with header `crc32c`.
8. After valid CRC, classify an unknown minor-version `msg_type`.
9. Decode payload fields, canonical minimum length, reserved values, enums,
   ranges, direction, and state semantics.
10. Dispatch or return a deterministic validation/`Nack` outcome.

Thus bad magic, incompatible major, type size-limit classification, non-zero
flags, and oversized length are all decided at the header before any allocation
or payload-sized access. An unknown type is still payload-framed and
CRC-checked before it produces `Nack(Unsupported)`. CRC precedes payload decode
so no corrupt semantic field is trusted. A framing failure that cannot be
safely correlated or recovered terminates the TCP connection; a CRC-valid
request/payload semantic failure uses the applicable `Nack`.

### 10.1 Normative Error Actions

The first applicable row wins. “Close” occurs after writing the reply when a
reply is specified. No endpoint may ever send a `Nack` in response to an
incoming `Nack`; it instead applies the none/keep or none/close behavior.

| Condition | Reply | Connection action |
| :--- | :--- | :--- |
| `magic != "SVXD"` | None | Close immediately |
| Header `version_major != 1`, incoming `msg_type == Hello` | `Nack(Incompatible)` | Close after reply; payload is not decoded |
| Header `version_major != 1`, incoming non-`Hello` type other than `Nack` (known or unknown) | `Nack(Incompatible)` | Close after reply; payload is not decoded |
| Header `version_major != 1`, incoming `Nack` | None | Close |
| Header `flags != 0` | `Nack(InvalidPayload)` unless incoming `msg_type == Nack` | Close after reply |
| `payload_len > maxPayloadBytes(msg_type)` (unknown-type cap is 64 KiB) or exceeds existing scratch | `Nack(ResourceLimit)` unless incoming `msg_type == Nack` | Close after reply |
| Complete payload has bad CRC-32C with an otherwise valid header | None | Close |
| Known major, unknown `msg_type`, CRC valid and `payload_len <= 64 KiB` | `Nack(Unsupported)` unless incoming type is itself `Nack` (unknown is distinct from 0x000B) | Keep |
| CRC-valid known payload is too short, malformed, has invalid reserved/enum/range/state, or violates semantic direction | `Nack(InvalidPayload)` or the specific semantic reason (`Unauthorized`, `LeaseRequired`, `LeaseHeld`, `InvalidState`, `Busy`, `NotFound`); none for incoming `Nack` | Keep |
| LAN `AuthResponse` has an invalid HMAC, nonce, or replay | `AuthResult(authenticated=0)` | Keep unauthenticated; on the third failure send the result before closing |
| Pairing or upload/transfer semantic limit failure | Specific `Nack` as §5 | Keep unless the frame cannot be safely re-framed |

Unknown-type frames must be fully CRC-checked before `Unsupported` is sent.
Bad-CRC frames never establish reliable `seq` or `msg_type` correlation and
receive no reply.

## 11. Golden Wire Vectors

These are complete header + payload vectors computed with the reflected
CRC-32C pseudocode in §2.2. Every byte, including the LE CRC at offsets 20–23,
is normative.

### 11.1 `Hello` (`seq=1`, capabilities=`1`, name=`Milestone3Client`)

Payload CRC-32C: `0x878A64F8` (wire bytes `F8 64 8A 87`).

```text
00: 53 56 58 44 01 00 00 00 01 00 00 00 28 00 00 00
16: 01 00 00 00 F8 64 8A 87 01 00 00 00 00 00 00 00
32: 4D 69 6C 65 73 74 6F 6E 65 33 43 6C 69 65 6E 74
48: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
```

### 11.2 `HelloAck` (`seq=2`, USB, no auth, session=`0x1122334455667788`)

Payload CRC-32C: `0x19FD24BD` (wire bytes `BD 24 FD 19`); timeout is 5,000 ms.

```text
00: 53 56 58 44 01 00 00 00 02 00 00 00 20 00 00 00
16: 02 00 00 00 BD 24 FD 19 00 01 00 00 88 77 66 55
32: 44 33 22 11 00 00 00 00 00 00 00 00 00 00 00 00
48: 00 00 00 00 88 13 00 00
```

### 11.3 `Nack(Incompatible)` (`seq=3`, request `seq=1`)

Rejected type is `Hello`; `detail=0`. Payload CRC-32C:
`0x987B67EF` (wire bytes `EF 67 7B 98`).

```text
00: 53 56 58 44 01 00 00 00 0B 00 00 00 0C 00 00 00
16: 03 00 00 00 EF 67 7B 98 01 00 01 00 01 00 00 00
32: 00 00 00 00
```

### 11.4 `Ping` (`seq=4`, timestamp=`0x0102030405060708`)

Payload CRC-32C: `0x26F9021C` (wire bytes `1C 02 F9 26`).

```text
00: 53 56 58 44 01 00 00 00 07 00 00 00 08 00 00 00
16: 04 00 00 00 1C 02 F9 26 08 07 06 05 04 03 02 01
```

## 12. Test Obligations

Milestone 3 tests shall verify byte parity for all golden vectors, the
`"123456789"` check value, all message round-trips, byte-wise/split/coalesced
`FrameReader` feeding, and deterministic rejection of bad magic, unsupported
version, unknown type, wrong cap, bad CRC, and malformed payloads. Allocation
counting must show pre-allocation/header and incremental codec paths use zero
internal allocations. Tests must also cover major/minor `Nack` behavior, the
2 M/4 M mesh boundaries, every-index range checking across chunk splits,
optional `NaN` deviation, transfer CRC mismatch, and deterministic fuzzing.

