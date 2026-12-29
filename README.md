> **Evaluation & Commercial Licensing:** Free for non-commercial evaluation and internal benchmarking (see `LICENSE`). For commercial fleet deployment, custom integrations, source escrow, or NDA inquiries, email **pileaniket5@gmail.com**.

# Project Binary (`pb`)

**Single-binary robotics black box, multi-sensor MCAP compressor, and compliance ledger.**

`pb` ships as a statically linked Rust binary on Linux `musl` (no runtime shared libraries required) built for edge robots and air-gapped fleets. It combines lossless and precision-bounded LiDAR/Depth compression, crash-recoverable `.pbf` recording, zero-unpack Foxglove/Python streaming, zero-trust per-robot Ed25519 Fleet Hub authentication, optional native `https://` TLS (`--features tls`), direct BYO-S3/MinIO/R2 SigV4 offload, and offline evidence exports aligned with **EU Machinery Regulation (EU) 2023/1230** (mandatory January 20, 2027) and **EU CRA Article 14** reporting workflows.

> **Important:** `pb` provides technical evidence infrastructure (hash-chained logs, tamper checks, signed reports, SBOMs). Software alone does not certify a machine; OEMs remain responsible for risk assessments and conformity assessments.

---

## Release Artifacts (`v1.0.0`, built with `--features tls`)

| Artifact | Size | SHA-256 | Notes |
| --- | ---: | --- | --- |
| `pb_1.0.0_amd64.deb` | `2,077,902 B` (1.98 MiB) | `65d647a0df7da6f2849ebb2f5c37c6fb6cbff3b1806b5d010bd405b0c85b86d7` | Static `x86_64-unknown-linux-musl` binary (`5,313,896 B`) + systemd units |
| `pb_1.0.0_arm64.deb` | `1,889,096 B` (1.80 MiB) | `a924924e15ff54a1b6baec84d750ddc59932e567902fe7c0e77c06eee3cfd0ff` | Static `aarch64-unknown-linux-musl` binary (`4,207,440 B`) + systemd units |
| `pb.exe` | `5,790,720 B` (5.52 MiB) | `6fe12e4a86a70e2adaa86f0deed857cc95ecd1ddf84fe9e65ffd7e26e4d041df` | Windows `x86_64` standalone CLI |
| `pb_core.dll` | `2,862,080 B` (2.73 MiB) | `af8ab2efe51d183eb3b225ee64794787f6d38457aa7471046a083770af1f41f8` | Windows `x86_64` C-ABI library (`ABI v4` + `pb_fleet` `ABI v1`) |
| `libpb_core.so` | `2,515,760 B` (2.40 MiB) | `60e73ddc3fe3fc80d6ed5abde8ea78a87b00dd6a7c5f45874cedb498e35a47a5` | Linux `x86_64-unknown-linux-gnu` C-ABI library (18 exported `pb_*` symbols) |

* **TLS vs zero-crate builds:** The release binaries above are compiled with `--features tls` (`rustls@0.23.49`, `ring@0.17.14`, `webpki-roots@0.26.11`, `rustls-pemfile@2.2.0`), enabling native `https://` with strict certificate validation and `--ca-cert <pem>` / `SSL_CERT_FILE` support. Building with `--no-default-features` yields a pure Rust `std`-only binary (`external_crates: 0`). `pb audit sbom` reports the truthful crate count for whichever build is executed (`4` for TLS release binaries, `0` for `std`-only builds).

Verify installed `.deb`:
```bash
sudo dpkg -i pb_1.0.0_amd64.deb   # or pb_1.0.0_arm64.deb
pb audit sbom --out pb.sbom.json  # CycloneDX 1.5 JSON with live binary SHA-256
```

---

## Open Specification & Bus-Factor Mitigation

* **`PBF3_SPEC.md`** — Byte-level `PBF3` container specification (`PBM3` metadata, `PBW3` windows, `PBR3` raw-exact markers, trailer, BE64 EOF locator, CRC32 / `sha256_8` / HMAC-SHA256, layout IDs `0..=13`, `CdrKind 0..=8`, `fleet_recover`).
* **`open_reader/pbf_inspect.py`** — MIT-licensed, Python 3 stdlib-only container & integrity verifier. **Scope note:** verifies framing, offsets, CRC32, `sha256_8`, and optional HMAC-SHA256 independently of `pb`; it does **not** decode compressed sensor payloads.
* **`ESCROW_AND_DECODER_POLICY.md`** — Decoder licensing, continuity, and source-escrow policy for OEM deployments.

---

## What `pb` Includes

* **Multi-Sensor Compression (`.pbf` / `PBF3`):**
  * Specialized lossless & `--precision` bounded codecs for `PointCloud2`, `LivoxCustomMsg`, `DepthImage` (`sensor_msgs/msg/Image` `16UC1`/`32FC1`), `Imu`, `Odometry`, `LaserScan`, `AutoStride`, and structured text/CSV/JSON (`AUTO_COL+NUM`).
  * Zero-probing `LAYOUT_RAW` passthrough (`CDR_MEDIA`) for `CompressedImage`, `CompressedVideo`, and `FFMPEGPacket`.
  * Hardware-accelerated CRC32 (PCLMULQDQ / ARMv8 CRC32), `x86_64` SHA-NI, and AVX2/SSE4.1/NEON SIMD paths.
* **Crash Resilience & Bounded Memory:**
  * Synced `PBW3` windows with per-window CRC32 + `sha256_8`, atomic `sync_all()` + Unix parent-dir `sync_all()`, and `pb fleet recover` with upfront `PBF_FLAG_AUTH` key enforcement.
  * `--max-ram <16M|32M|64M|...>` low-RAM gating (`< 64 MiB` throttles concurrency and flushes mid-window).
* **Zero-Unpack Ecosystem Bridges:**
  * Built-in `foxglove.websocket.v1` + HTTP `Range` viewer (`pb fleet serve`).
  * C-ABI header (`include/pb_fleet.h`, C99 `-std=c99` and C++17 `-std=c++17` clean under `-Wall -Wextra -Werror`) with direct crash-safe `LivePbfWriter` and verified `libpb_core.so` runtime link smoke test.
  * Zero-dependency Python SDK (`python/pb_reader/`) for streaming `.pbf` straight into NumPy/Python with zero unpack to disk, plus a `LeRobotDataset v3.0` exporter (`pyarrow` Parquet or pure-stdlib JSONL+bin fallback).
  * ROS 2 `rosbag2_storage` plugin scaffold (`deploy/ros2_storage_pb/`, audited against `include/pb_fleet.h`).
* **Zero-Trust Fleet Hub, Native TLS & BYO Storage:**
  * `pb hub serve` with RBAC (`admin`, `robot`, `auditor`), resumable `256 KiB` chunked uploads, remote trigger policy push, and per-robot **Ed25519 request signing (`PB-HUB-REQ-V1`)** with bounded nonce replay protection (`--require-robot-sig`, `--robot-keys-dir`).
  * Unified `pb_http.rs` TLS client (`--features tls`) routing both Hub and S3 clients over native `https://` with strict cert verification and `--ca-cert <pem>` / `SSL_CERT_FILE`.
  * Pure-Rust **AWS SigV4 (`AWS4-HMAC-SHA256`)** S3/MinIO/R2 offload (`pb fleet s3-upload` and `pb fleet watch --s3-*`) supporting `HEAD` idempotent skip, single-shot `PUT` (`<= 5 MiB`), and Multipart Upload (`> 5 MiB`, abort on error).
* **Compliance & Audit Tooling:**
  * `pb keygen` / `pb audit sign` / `pb audit verify`: RFC 8032 Ed25519 signing for incident bundles.
  * `pb audit log-event` / `pb audit verify-ledger`: append-only SHA-256 + Ed25519 `compliance_ledger.jsonl`.
  * `pb audit export`: offline printable HTML Audit Dossier mapped to EU 2023/1230 Annex III (`§1.1.9`, `§1.2.1(f)`, `§1.2.1(b)`).
  * `pb audit cra-report`: structured EU CRA Article 14 JSON notification (`early-warning-24h` | `notification-72h` | `final-14d`), optionally Ed25519-signed.
  * `pb audit sbom`: truthful CycloneDX 1.5 JSON SBOM (`external_crates: 4` with `--features tls`, `0` with `--no-default-features`).

---

## Verified Benchmarks

Full raw 10-run tables, per-topic breakdowns, competitor baselines, and `ru_maxrss` measurements are recorded in [`real_10run_report.md`](real_10run_report.md).

### 1. 10-Run Summary — Linux Static `musl` `.deb` (`pb_1.0.0_amd64.deb`, WSL2 `x86_64`)

| Bag | Mode | Packed Size | Ratio (vs input) | 10-Run Median Pack / Unpack | Kernel `ru_maxrss` (`16M` / `32M` / `64M`) | Comparison |
| --- | --- | ---: | ---: | ---: | --- | --- |
| `realistic_50mb.mcap` (`50.02 MiB`, synthetic Ouster `PointCloud2`) | `lossless` | `20.96 MiB` (`21,979,748 B`) | `2.39x` | `186.2` / `422.1 MB/s` | `31.74` / `47.87` / `129.79 MiB` | `zstd-9`: `1.50x` (`35.06 MiB`, `39.0/371.9 MB/s`) |
| `realistic_50mb.mcap` (`50.02 MiB`, synthetic Ouster `PointCloud2`) | `quant (1mm)` | `9.31 MiB` (`9,766,801 B`) | `5.37x` | `266.6` / `410.7 MB/s` | — | `cloudini-1.6.0` (1mm+zstd): `4.84x` (`10.34 MiB`, `443.4/235.6 MB/s`) — `pb` is **9.96% smaller** with **1.74x faster decode** |
| `pivot_bev_orbit_area_5.mcap` (`74.12 MiB`, real Voxel51 PIVOT drone, `input=zstd`) | `lossless` | `72.67 MiB` (`76,200,543 B`) | `1.02x` (`1.04x` vs logical) | `174.1` / `270.0 MB/s` | `55.87` / `58.60` / `198.74 MiB` | `zstd-9`: `1.00x`, `lz4-9`: `1.00x` (`64.6 MiB` CompressedImage dominates) |
| `robotis_ev_button_push.mcap` (`154.23 MiB`, real RobotisAI ROS 2 manipulator)* | `lossless` | `149.09 MiB` (`156,336,477 B`) | `1.03x` | `144.9` / `266.8 MB/s` | `24.89` / `42.80` / `133.00 MiB` | `zstd-1`: `1.04x`, `lz4-1`: `1.03x` (`154.2 MiB` CompressedImage dominates; `/joint_states` `2.36x`, `/leader/joint_states` `12.78x`, `/tf` `7.16x`) |

\* **`robotis_ev_button_push.mcap` note:** Input bag has `2,016` non-monotonic `log_time` transitions across chunks; `pb fleet unpack` outputs chronological order (`0` non-monotonic). In Sprint 5.1, `pb fleet bench` exits **`0`** on **10 / 10** runs with `PASS (SHA-256 msgs exact, chronologically normalized from non-monotonic input)` via O(1)-RAM commutative 256-bit multiset verification + schema/channel checks.

### 2. ARM64 Functional Verification (`qemu-aarch64` Emulation Only)
* **`pb_1.0.0_arm64.deb`** passed `pb audit sbom` (`target=aarch64-linux`, `external_crates=4`) and `realistic_50mb.mcap` round-trip verification (`lossless`: `20.96 MiB`, `2.39x`, PASS; `quant 1mm`: `9.31 MiB`, `5.37x`, PASS). Emulated speeds (`33.8–78.4 MB/s`) are **not** representative of native Jetson Orin hardware throughput.

### 3. Synthetic Depth Codec (`640x480`, 30 frames, `FleetLevel::Fast`, Windows unit bench)

| Stream / Mode | Raw Size | Packed Size | Ratio | Encode MB/s | Decode MB/s |
| --- | ---: | ---: | ---: | ---: | ---: |
| `16UC1` lossless | `17.58 MiB` | `3.55 MiB` | `4.95x` | `140.2` | `120.9` |
| `16UC1` `2mm` | `17.58 MiB` | `2.70 MiB` | `6.52x` | `130.7` | `120.2` |
| `32FC1` lossless | `35.16 MiB` | `7.75 MiB` | `4.54x` | `248.9` | `159.7` |
| `32FC1` `1mm` | `35.16 MiB` | `3.64 MiB` | `9.66x` | `102.5` | `216.4` |

### 4. Linux `kill -9` Chaos Soak (baseline prior to Sprint 1–5 additions)
* `60s` run, `35` clips dropped -> `35` valid `.pbf` clips, `17` injected `SIGKILL` crashes, `0` interrupted clips requiring `fleet recover`, hash-chain `PASS (35 clips)`, Ed25519 ledger `PASS (2 entries)`, `pb hub serve` peak RSS `2,352 KiB` (~`2.3 MiB`).

---

## Quick Start

```bash
# 1. Pack & verify an MCAP bag (1mm bounded XYZ, non-XYZ bit-exact)
pb fleet bench recording.mcap --precision 1mm --level balanced --window 5s
pb fleet pack recording.mcap recording.pbf --precision 1mm --auth-key-file edge.key

# 2. Stream directly into Foxglove Studio (zero unpack)
pb fleet serve recording.pbf --bind 127.0.0.1 --port 8765 --auth-key-file edge.key

# 3. Generate Ed25519 keys & start zero-trust Fleet Hub
pb keygen --out-priv bot1.key --out-pub bot1.pub
pb hub serve ./hub_data --bind 127.0.0.1 --port 8787 \
  --admin-token-file admin.tok --auditor-token-file audit.tok \
  --require-robot-sig --robot-keys-dir ./robot_keys

# 4. Run edge watcher daemon with native HTTPS/TLS Hub or BYO-S3 offload
pb fleet watch ./ros_bags --out-dir ./archive --max-disk 20G \
  --ed25519-key bot1.key --robot-id bot1 \
  --s3-endpoint https://minio.internal:9000 --ca-cert /etc/ssl/certs/internal-ca.pem \
  --s3-bucket fleet-logs --s3-region us-east-1

# 5. Export compliance evidence & independently inspect framing
python3 open_reader/pbf_inspect.py recording.pbf
pb audit export ./incidents/inc_01 --out dossier.html --ledger ./archive/compliance_ledger.jsonl --pubkey bot1.pub
pb audit cra-report ./incidents/inc_01 --out cra_24h.json --stage early-warning-24h --ed25519-key bot1.key
pb audit sbom --out pb.sbom.json
```

```python
from pb_reader import PbfReader, export_lerobot_v3

with PbfReader("recording.pbf") as r:
    for topic, ch, seq, log_ns, pub_ns, payload in r.iter_messages(topics=["/ouster/points"]):
        pass  # direct streaming, zero unpack to disk

export_lerobot_v3("recording.pbf", "./lerobot_out", topics=["/ouster/points"], fps=10.0)
```

---

## Build & Test

* **Windows unit tests (0 compiler warnings):**
  * `cargo test --manifest-path rust_core/Cargo.toml --release --lib --no-default-features` — **117 passed; 0 failed** (`0` external crates)
  * `cargo test --manifest-path rust_core/Cargo.toml --release --lib --features eval` — **118 passed; 0 failed**
  * `cargo test --manifest-path rust_core/Cargo.toml --release --lib --features tls` — **118 passed; 0 failed** (includes in-process `rustls` custom-CA verification & rejection tests)
* **Debian packages:** `./deploy/build_deb.sh <pb_musl_bin> 1.0.0 <amd64|arm64> dist_linux`

---

## Known Limitations (Transparency Note)

* **Native ARM64 & depth hardware benchmarks:** ARM64 verification was performed under `qemu-aarch64` user-mode emulation; native NVIDIA Jetson Orin throughput and real RealSense/Orbbec depth bags have not yet been benchmarked.
* **ROS 2 plugin live build:** `include/pb_fleet.h` passes strict `gcc -std=c99` / `g++ -std=c++17` checks and `libpb_core.so` passes a C99 runtime smoke test, and `deploy/ros2_storage_pb/src/pb_storage_plugin.cpp` has been ABI-audited line-by-line, but live `colcon build` / `ros2 bag record -s pb` has not yet been executed in a ROS 2 container (`/opt/ros` and `docker` were absent in the build environment).
* **Independent inspector scope:** `open_reader/pbf_inspect.py` verifies container framing, CRC32, `sha256_8`, and HMAC-SHA256 only — it does not decompress sensor payloads.
* **Crypto on ARM64:** `sha256.rs` uses portable scalar SHA-256 on `aarch64` (ARMv8 Crypto Extension intrinsics not yet added).
