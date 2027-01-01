# PBF3 Binary Container Specification

**Format:** Project Binary Fleet Container (`PBF3`, version `3`; legacy reader compatibility for `PBF2`, version `2`)  
**Byte Order:** Little-endian everywhere **except** the 20-byte EOF locator (`trailer_offset` and `trailer_len` are **big-endian** `u64`).  
**Verification Basis:** Every field, offset, flag, magic sequence, checksum, and HMAC rule below is audited directly against the reference `PBF3` codec implementation.

---

## 1. High-Level File Layout

```text
+-------------------------------------------------------------------+
| 16-byte File Header (PBF3)                                        |
+-------------------------------------------------------------------+
| Stream of self-delimiting blocks (repeated, any interleaving):    |
|   - PBM3  Metadata Block  (profile, library, schemas, channels)   |
|   - PBW3  Window Block    (compressed time-window messages)       |
|   - PBR3  Raw-Exact Card  (optional; only if PBF_FLAG_RAW_EXACT)  |
+-------------------------------------------------------------------+
| Fast Trailer Body (`tbody`, length = `t_len`)                     |
+-------------------------------------------------------------------+
| `meta_sha8` (8 bytes = SHA-256(hdr || tbody)[0..8])               |
+-------------------------------------------------------------------+
| Optional `hmac_sha256` (32 bytes; present iff PBF_FLAG_AUTH set)  |
|   = HMAC-SHA256(auth_key, hdr || tbody)                           |
+-------------------------------------------------------------------+
| 20-byte EOF Locator (`t_off` BE64 | `t_len` BE64 | "PBF3")        |
+-------------------------------------------------------------------+
```

Minimum valid file size: `16 + 8 + 20 = 44` bytes (plus 32 bytes if `PBF_FLAG_AUTH` is set).

---

## 2. File Header (16 bytes, offset `0`)

| Offset | Size | Type | Field | Notes |
| ---: | ---: | --- | --- | --- |
| `0` | `4` | `[u8; 4]` | `magic` | ASCII `"PBF3"` (`0x50 0x42 0x46 0x33`) or legacy `"PBF2"` |
| `4` | `1` | `u8` | `version` | `3` for `PBF3` (`2` for `PBF2`) |
| `5` | `1` | `u8` | `flags` | Bitmask (table below) |
| `6` | `2` | `[u8; 2]` | `reserved` | MUST be `0x00, 0x00` |
| `8` | `8` | `u64 LE` | `window_ns` | Target window duration in nanoseconds (MUST be `> 0`) |

### Header Bitflags (`flags`, byte `5`)

| Bit | Mask | Constant | Meaning |
| ---: | --- | --- | --- |
| 0 | `0x01` | `PBF_FLAG_AUTH` | File carries a 32-byte `HMAC-SHA256` tag after `meta_sha8`. |
| 1 | `0x02` | `PBF_FLAG_RAW_EXACT` | Input was unchunked raw MCAP; a `PBR3` replay card enables exact container-level reconstruction. |
| 2 | `0x04` | `PBF_FLAG_PREV_CHAIN` | Trailer includes a 32-byte `prev_clip_sha256` chaining to the preceding clip file. |
| 3 | `0x08` | `PBF_FLAG_QUANT` | At least one topic used precision-bounded quantization (`LAYOUT_CDR_QUANT = 13`); trailer ends with `precision_um: u32 LE`. |

---

## 3. Primitive Encodings

- **String (`str`):** `len: u32 LE` followed by `len` UTF-8 bytes.
- **String Map (`map`):** `len_bytes: u32 LE` containing packed entries `(key: str, val: str)`.
- **Unsigned Varint (`uvarint`):** Standard 7-bit-per-byte LEB128 (`MSB = 1` continues, `MSB = 0` terminates).
- **CRC32:** Standard IEEE 802.3 CRC-32 (`0xEDB88320` reflected polynomial).

---

## 4. Stream Blocks

### 4.1 `PBM3` Metadata Block

| Offset | Size | Type | Field |
| ---: | ---: | --- | --- |
| `0` | `4` | `[u8; 4]` | `"PBM3"` |
| `4` | `4` | `u32 LE` | `m_len` (byte length of `mbody`) |
| `8` | `4` | `u32 LE` | `m_crc32` = `CRC32("PBM3" \|\| m_len_le4 \|\| mbody)` |
| `12` | `m_len` | `bytes` | `mbody` |

`mbody` contents:
1. `profile: str`
2. `library: str`
3. `schema_count: u32 LE`
4. Repeated `schema_count` times: `schema_body_len: u32 LE`, `schema_body`:
   - `id: u16 LE`, `name: str`, `encoding: str`, `data_len: u32 LE`, `data: [u8; data_len]`
5. `channel_count: u32 LE`
6. Repeated `channel_count` times: `channel_body_len: u32 LE`, `channel_body`:
   - `id: u16 LE`, `schema_id: u16 LE`, `topic: str`, `message_encoding: str`, `metadata: map`

### 4.2 `PBW3` Window Block

36-byte header (`PBW3_HDR_SIZE = 36`) followed by `payload_len` bytes of compressed window payload:

| Offset | Size | Type | Field |
| ---: | ---: | --- | --- |
| `0` | `4` | `[u8; 4]` | `"PBW3"` |
| `4` | `4` | `u32 LE` | `window_id` |
| `8` | `8` | `u64 LE` | `start_ns` (earliest message `log_time` in window) |
| `16` | `8` | `u64 LE` | `end_ns` (latest message `log_time` in window) |
| `24` | `8` | `u64 LE` | `payload_len` |
| `32` | `4` | `u32 LE` | `w_crc32` = `CRC32(whdr[0..32] \|\| payload)` |
| `36` | `payload_len` | `bytes` | `payload` (addressed by `WindowEntry.file_offset`) |

Inside `payload`:
1. `order_len: uvarint`, `order_raw: [u8; order_len]` (v6-packed topic replay order card).
2. `topic_count: uvarint`.
3. Topic offset table (`topic_count` × 10 bytes):
   - `channel_id: u16 LE`
   - `lane_offset: u32 LE` (relative to `lane_base`, immediately after the topic table)
   - `lane_len: u32 LE`
4. Topic lanes starting at `lane_base`. Each lane begins with:
   - `msg_count: uvarint` (if `0`, lane ends immediately)
   - `t0: u64 LE` (first `log_time`)
   - If `msg_count >= 2`: `zd1: uvarint` (zigzag first timestamp delta)
   - If `msg_count >= 3`: `dlen: uvarint`, `log_time_deltas: [u8; dlen]`
   - `pub_diff_flag: u8`: `0` (equal to `log_time`), `1` (+ `uvarint` constant diff), `2` (+ `uvarint` len + lane)
   - `seq_flag: u8`: `0` (zero), `1` (+ `u32 LE` constant), `2` (+ `u32 LE` first seq + if `msg_count >= 2`: `uvarint` len + lane)
   - `lens_flag: u8`: `0` (+ `u32 LE` constant payload length), `1` (+ `uvarint` len + lane)
   - `layout: u8` (Layout ID table in Section 6)
   - `payload_blob_len: uvarint`, `payload_blob: [u8; payload_blob_len]`
     - If `layout == LAYOUT_CDR_QUANT (13)` and `payload_blob_len >= 4`, bytes `0..4` are `quant_step_um: u32 LE`.

### 4.3 `PBR3` Raw-Exact Replay Card (optional)

| Offset | Size | Type | Field |
| ---: | ---: | --- | --- |
| `0` | `4` | `[u8; 4]` | `"PBR3"` |
| `4` | `8` | `u64 LE` | `blob_len` |
| `12` | `blob_len` | `bytes` | `uvarint do_len`, `do_c` (v6-packed record order), `uvarint st_len`, `st_c` (v6-packed MCAP summary tail) |

---

## 5. Fast Trailer, Authentication & EOF Locator

### 5.1 Trailer Body (`tbody`)

Serialized sequentially with zero padding:
1. `profile: str`
2. `library: str`
3. `total_messages: u64 LE`
4. `start_ns: u64 LE`
5. `end_ns: u64 LE`
6. `has_prev_clip: u8` (`0` = none; `1` = followed by `prev_clip_sha256: [u8; 32]`)
7. `raw_blob_off: u64 LE` (file offset to `PBR3` payload, `0` if absent)
8. `raw_blob_len: u64 LE`
9. `schema_count: u32 LE`, then `schema_count` × `(len: u32 LE, schema_body)`
10. `channel_count: u32 LE`, then `channel_count` × `(len: u32 LE, channel_body)`
11. `metadata_count: u32 LE`, then `metadata_count` × `(len: u32 LE, metadata_body)` where `metadata_body = (name: str, metadata: map)`
12. `attachment_count: u32 LE`, then `attachment_count` × `(len: u64 LE, attachment_body)` where `attachment_body = (log_time: u64 LE, create_time: u64 LE, name: str, media_type: str, data_len: u64 LE, data: [u8; data_len], crc32: u32 LE)`
13. `topic_count: u32 LE`, then `topic_count` × `TopicSummary`:
    - `topic: str`
    - `messages: u64 LE`
    - `raw_payload_bytes: u64 LE`
    - `comp_payload_bytes: u64 LE`
    - `winning_layout: u8`
    - `cdr_kind: u8`
    - `stride: u32 LE`
14. `window_count: u32 LE`, then `window_count` × `WindowEntry` (48 bytes each):
    - `window_id: u32 LE`
    - `start_ns: u64 LE`
    - `end_ns: u64 LE`
    - `topic_mask: u64 LE` (bit `cid` set for `channel_id < 64`)
    - `file_offset: u64 LE` (offset of `PBW3` **payload**, immediately after the 36-byte `PBW3` header)
    - `byte_len: u32 LE` (equals `PBW3.payload_len`)
    - `sha8: [u8; 8]` (first 8 bytes of `SHA-256(PBW3.payload)`)
15. Conditional (present **iff** `(flags & PBF_FLAG_QUANT) != 0`):
    - `precision_um: u32 LE` (MUST be `>= 10`)

### 5.2 Integrity & Authentication Footer

Immediately after `tbody`:
- `meta_sha8`: `[u8; 8]` = `SHA-256(hdr[0..16] || tbody)[0..8]` (always present, verified with constant-time comparison).
- `hmac_sha256`: `[u8; 32]` = `HMAC-SHA256(auth_key, hdr[0..16] || tbody)` (present **iff** `(flags & PBF_FLAG_AUTH) != 0`).

### 5.3 EOF Locator (final 20 bytes)

| Offset from EOF | Size | Type | Field |
| ---: | ---: | --- | --- |
| `-20` | `8` | `u64 BE` | `t_off` (file offset where `tbody` starts) |
| `-12` | `8` | `u64 BE` | `t_len` (byte length of `tbody`) |
| `-4` | `4` | `[u8; 4]` | `"PBF3"` (must equal `hdr[0..4]`) |

Exact length invariant:
`t_off + t_len + 8 + (32 if PBF_FLAG_AUTH else 0) + 20 == file_size`

### 5.4 Multi-Clip Hash Chaining

When clip `i` is packed with `prev_clip_sha256`, the value is the full 32-byte `SHA-256` of the entire preceding `.pbf` file (`clip[i - 1]`). `pb fleet verify-chain` validates HMAC authenticity on every clip and checks `ct_eq(clip[i].prev_clip_sha256, SHA-256(clip[i - 1]))`.

---

## 6. Topic Layout IDs & `CdrKind` Identifiers

### Layout IDs (`layout: u8`)

| ID | Name | Purpose |
| ---: | --- | --- |
| `0` | `RAW` | Uncompressed / zero-probing passthrough (used for `CompressedMedia` and high-entropy topics) |
| `1` | `RECORD_TRANSPOSE` | Byte-plane transposition |
| `2` | `TRANSPOSE+SUB` | Transposition + delta subtraction |
| `3` | `TRANSPOSE+XOR` | Transposition + XOR delta |
| `4` | `NL_JOIN` | Newline-joined text records |
| `5` | `STRIDE16` | 16-bit stride plane split |
| `6` | `STRIDE16+SUB` | 16-bit stride + subtraction |
| `7` | `STRIDE32` | 32-bit stride plane split |
| `8` | `STRIDE32+SUB` | 32-bit stride + subtraction |
| `9` | `CDR_COL` | Legacy `PBF2` CDR columnar layout (read compatibility) |
| `10` | `AUTO_COL+NUM` | Structured text/JSON/CSV columnar numeric delta |
| `11` | `MULTI_COL` | Multi-lane columnar sub-block codec (Stage-2 lane IDs `0..=13`, table below) |
| `12` | `CDR_PHYS` | Typed lossless physics predictors (`ptag`: `0` generic, `1` Livox, `2` legacy PC2 single-mode, `3` PC2 v3 per-field modes, `4` DepthImage lossless, `5` per-frame sorted `u16` Image palette with `uniq <= 256`, 100% lossless) |
| `13` | `CDR_QUANT` | Precision-bounded quantized predictors (`qtag`: `1` Livox quant, `2` legacy PC2, `3` PC2 per-field modes, `4` PC2 compact qNaN bitmask, `5` PC2 compact zero/qNaN/mixed sentinel, `6` dispatched by `cdr_kind`: `CDR_PC2` → `QTAG_PC2_Q6`, `CDR_DEPTH` → DepthImage quantized) |

### Stage-2 Columnar Lane IDs (`MULTI_COL` & `qtag=6` sub-blocks)

| ID | Constant | Module | Codec |
| ---: | --- | --- | --- |
| `0` | `LANE_CONST` | `mcap_fleet.rs` | Single repeated byte value |
| `1` | `LANE_RLE` | `mcap_fleet.rs` | Byte run-length encoding |
| `2` | `LANE_SUB_RANGE` | `mcap_fleet.rs` | 1D byte-delta + 4-stream static range coder |
| `3` | `LANE_XOR_RANGE` | `mcap_fleet.rs` | 1D byte-XOR + 4-stream static range coder |
| `4` | `LANE_RAW_RANGE` | `mcap_fleet.rs` | 4-stream static range coder |
| `5` | `LANE_RAW` | `mcap_fleet.rs` | Raw uncompressed bytes |
| `6` | `LANE_LZ_RAW` | `mcap_fleet.rs` | Legacy LZ + range coder |
| `7` | `LANE_LZ_SUB` | `mcap_fleet.rs` | Legacy byte-delta + LZ + range coder |
| `8` | `LANE_LZ_XOR` | `mcap_fleet.rs` | Legacy byte-XOR + LZ + range coder |
| `9` | `LANE_LZ4_FAST` | `stage2_fast.rs` | L1 16 KiB hash-table LZ4 raw block (`u64` match compare & wild-copy decode) |
| `10` | `LANE_HUFF4X` | `stage2_fast.rs` | 4-stream 11-bit length-limited canonical Huffman (4 KiB L1 table, 16 syms/iter) |
| `11` | `LANE_HUFF4X_SUB` | `stage2_fast.rs` | 1D byte-delta + `HUFF4X` |
| `12` | `LANE_HUFF4X_XOR` | `stage2_fast.rs` | 1D byte-XOR + `HUFF4X` |
| `13` | `LANE_LZ4_SUB` | `stage2_fast.rs` | 1D byte-delta + `LZ4_FAST` |

> **Skew Fallback (`stage2_fast.rs`):** On `FleetLevel::Balanced`, when the fast-lane winner still has high skew that `static4x` compresses meaningfully better, `encode_subblock_fast` falls back to `LANE_RAW_RANGE`/`LANE_SUB_RANGE`/`LANE_XOR_RANGE` (IDs `2..=4`). On `FleetLevel::Fast`, `stage2_fast` stays purely on `LZ4`/`HUFF4X`/`RLE`/`CONST`/`RAW`.

### `qtag = 6` (`QTAG_PC2_Q6`) Summary

Dispatched inside `LAYOUT_CDR_QUANT = 13` when `cdr_kind == CDR_PC2 (1)` (note: `qtag = 6` with `cdr_kind == CDR_DEPTH (7)` dispatches to `depth_pred.rs` quantized depth codec). Header flags: bit 0 `Q6_FLAG_IS_LE`, bit 1 `Q6_FLAG_HAS_GRID`, bit 2 `Q6_FLAG_HAS_ROW_SPECS`, bit 3 `Q6_FLAG_HAS_SPECIAL_ESC`.

- **Single-pass L1/L2-tiled AoS ↔ SoA** (`TILE_PTS = 4096`) with schema-derived offsets (zero hardcoded sensor/topic/field names or `point_step`).
- **Validity mask (`mask_mode`):** `0` all valid, `1` all invalid, `2` packed bitmask; `inv_sentinel_mode`: `0` canonical qNaN (`0x7FC0_0000`), `1` all-zero (`±0.0`), `2` per-invalid kind bitmask. Non-canonical NaNs, `±Inf`, and out-of-range floats are stored verbatim in `special_esc_raw`.
- **XYZ predictors (`pmode 1..=5`):** `1=XYZ_PREV_1D`, `2=XYZ_LINEAR_2D`, `3=XYZ_LAG_K`, `4=XYZ_MEDIAN_2D`, `5=XYZ_KEY_LAST` (dynamic ring/key column). Active bytes `1..=4`, or `XYZ_AB_SVB = 5` for SIMD StreamVByte (`svb_encode_u32` / `svb_decode_chunk_raw`, SSSE3 `pshufb` / NEON `vqtbl1q_u8` / scalar).
- **11 aux field modes (`1..=11`):** `1=AUX_CONST`, `2=AUX_RAW_COLS`, `3=AUX_DELTA_1D`, `4=AUX_DELTA_2D_ORDER2`, `5=AUX_ROW_LAG_DELTA`, `6=AUX_MED_2D`, `7=AUX_RLE`, `8=AUX_DELTA_RLE`, `9=AUX_PALETTE`, `10=AUX_FLOAT_PRED` (bit-exact `FP_XOR_DELTA=1`, `FP_SORTABLE_DELTA=2`, `FP_SORTABLE_ORDER2=3`, `FP_SORTABLE_LAG_K=4`), `11=AUX_XYZ_NORM_RESIDUAL`.
- **Invalid-slot elision (`elide_inv`):** Triggered whenever `tm.n_inv > 0 && tm.n_valid > 0` and all invalid slots share one constant value (integers, exact integer-valued floats tested strictly on valid points, or raw `inv_bits` bit pattern for continuous `FLOAT32`/`FLOAT64` fields). Stores the constant once per window and encodes only the `n_valid` valid entries.
- **Bit-exact schema-driven padding (`pad_diff = 0`):** Undeclared inter-field/trailing struct padding and end-of-row padding each use `PAD_ALL_ZERO (0)`, `PAD_CONST_PATTERN (1)` (stored once per window), or `PAD_VARIABLE (2)` (compressed losslessly).
- **Cross-window mode hint cache (`Q6ModeHintCache`):** Active on `FleetLevel::Balanced` only (`HINT_VERIFY_PTS = 512`, `HINT_DRIFT_RATIO = 1.03`). Disabled on `FleetLevel::Fast` so `Fast` stays deterministic per window.

### `CdrKind` IDs (`cdr_kind: u8`)

| ID | Name | ROS / Foxglove Schema |
| ---: | --- | --- |
| `0` | `NONE` | Non-CDR / generic |
| `1` | `CDR_PC2` | `sensor_msgs/msg/PointCloud2` |
| `2` | `CDR_LIVOX` | `livox_ros_driver2/msg/CustomMsg` (and v1) |
| `3` | `CDR_IMU` | `sensor_msgs/msg/Imu` |
| `4` | `CDR_ODOM` | `nav_msgs/msg/Odometry` |
| `5` | `CDR_SCAN` | `sensor_msgs/msg/LaserScan` |
| `6` | `CDR_AUTO` | Auto-detected fixed-stride binary records |
| `7` | `CDR_DEPTH` | `sensor_msgs/msg/Image` (`16UC1` / `32FC1`, unpadded rows; others fall back) |
| `8` | `CDR_MEDIA` | `CompressedImage`, `CompressedVideo`, `FFMPEGPacket` (zero-probing `LAYOUT_RAW`) |

---

## 7. Power-Loss Recovery Rules (`fleet_recover`)

1. Validates the 16-byte `PBF3` header (`magic == "PBF3"`, `version == 3`, `reserved == 0`, `window_ns > 0`).
2. **HMAC guard:** If `(hdr[5] & PBF_FLAG_AUTH) != 0` and no `auth_key` is supplied, recovery aborts with `AuthError` to prevent silently stripping authentication from an authenticated recording.
3. Scans forward from byte offset `16`:
   - `PBM3`: verifies length `<= max_ram`, bounds, `CRC32`, and full schema/channel parse.
   - `PBW3`: verifies length `<= max_ram`, bounds, `CRC32`, order-log bounds, topic table bounds, and topic lane headers (`peek_topic_lane_summary`).
   - Stops cleanly at the first truncated/corrupt/unknown tag and discards the damaged tail.
4. Writes a new valid `PBF3` Fast Trailer, `meta_sha8`, optional `HMAC-SHA256`, and 20-byte EOF locator to a temp file, updates the header (including `PBF_FLAG_QUANT` if any salvaged lane used `LAYOUT_CDR_QUANT`), calls `sync_all()` on the file, atomically renames over the target path, and calls `sync_all()` on the parent directory (POSIX).
