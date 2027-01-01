> **Evaluation & Commercial Licensing:** Free for non-commercial evaluation and internal benchmarking (see `LICENSE`). For commercial fleet deployment, custom integrations, source escrow, or NDA inquiries, email **pileaniket5@gmail.com**.

# Project Binary (`pb`)

**Single-binary robotics black box, multi-sensor MCAP compressor, and compliance ledger.**

`pb` ships as a statically linked Rust binary on Linux `musl` (no runtime shared libraries required) built for edge robots and air-gapped fleets. It combines lossless and precision-bounded LiDAR/Depth compression, crash-recoverable `.pbf` recording, zero-unpack Foxglove/Python streaming, zero-trust per-robot Ed25519 Fleet Hub authentication, optional native `https://` TLS (`--features tls`), direct BYO-S3/MinIO/R2 SigV4 offload, and offline evidence exports aligned with **EU Machinery Regulation (EU) 2023/1230** (mandatory January 20, 2027) and **EU CRA Article 14** reporting workflows.

> **Important:** `pb` provides technical evidence infrastructure (hash-chained logs, tamper checks, signed reports, SBOMs). Software alone does not certify a machine; OEMs remain responsible for risk assessments and conformity assessments.

---

## Release Artifacts (`v1.1.0`, built with `--features tls`)

| Artifact | Size | SHA-256 | Notes |
| --- | ---: | --- | --- |
| `pb_1.1.0_amd64.deb` | `2,336,704 B` (2.23 MiB) | `ef22b73eedc119b40d57d177e1148b17b313198a7fff451bc812d2e382690fa5` | Static `x86_64-unknown-linux-musl` binary + systemd units |
| `pb_1.1.0_arm64.deb` | `2,130,190 B` (2.03 MiB) | `f46f89ddc0295a313677887152df6591ced706009b8f1f00abc0476b64843b2b` | Static `aarch64-unknown-linux-musl` binary + systemd units |
| `pb.exe` | `6,684,672 B` (6.38 MiB) | `371ebc8b0c66e52df8c2aca00ed90f801ce8667f2fad968e1ffe3b66af836ea7` | Windows `x86_64` standalone CLI |
| `pb_core.dll` | `3,270,144 B` (3.12 MiB) | `86b9a08984643276c54954a4ff1e3c0e5d1d72cf634d2276e33c98c438302bd0` | Windows `x86_64` C-ABI library |
| `libpb_core.so` | `3,136,680 B` (2.99 MiB) | `27fcefab7123a4450ed738d677ede7981b892fbc88e8b12f8f7b6bd4db5cb671` | Linux `x86_64-unknown-linux-gnu` C-ABI library |
| `libpb_core_aarch64.so` | `2,569,216 B` (2.45 MiB) | `d1d489ad9b5214ce61726da8bb5ff028591c5b6413f9e31217af4a41c1124d89` | Linux `aarch64-unknown-linux-gnu` C-ABI library |
| `pb-unpack` | `1,606,760 B` (1.53 MiB) | `fe753953aad037d73e10dd4239b5e2e4a7660ee74662cf6a63525653d167ebe4` | Linux `x86_64` standalone read-only/zero-DRM unpacker & verifier |
| `pb-unpack-arm64` | `1,323,768 B` (1.26 MiB) | `9f0c74d6fd27250dd1acd9af4f7c60cc3996e0657b761c124b93b81dfe95ee6b` | Linux `aarch64` standalone read-only/zero-DRM unpacker & verifier |
| `pb-unpack.exe` | `1,249,792 B` (1.19 MiB) | `66a4f7182008952ca74283d49a663a0e0a487b9ab181547db928ad12792efac3` | Windows `x86_64` standalone read-only/zero-DRM unpacker & verifier |
| `ros-humble-rosbag2-storage-pb_1.1.0_amd64.deb` | `1,682,492 B` (1.60 MiB) | `fde214172218329720000262ed3dd2de6fb2babccf96b1ba6b2a87fa2cba7c3d` | ROS 2 Humble `rosbag2_storage` plugin `.deb` (`amd64`, `$ORIGIN` RPATH) |
| `ros-jazzy-rosbag2-storage-pb_1.1.0_amd64.deb` | `1,680,394 B` (1.60 MiB) | `1ce3ec5b8e49a3ee50b38d4d418ac89d0fdc45080a9631af212d41d0d2801d50` | ROS 2 Jazzy `rosbag2_storage` plugin `.deb` (`amd64`, `$ORIGIN` RPATH) |
| `ros-lyrical-rosbag2-storage-pb_1.1.0_amd64.deb` | `1,679,384 B` (1.60 MiB) | `b7bf2762adb1dcc74a6f076d107ac280b3d8a8937245b45b31898da82b4e2af4` | ROS 2 Lyrical `rosbag2_storage` plugin `.deb` (`amd64`, `$ORIGIN` RPATH) |
| `ros2-pb-plugin-humble-amd64.tar.gz` | `2,132,115 B` (2.03 MiB) | `16cd0d3a265742e75e6d639934461d16992106ef1ced9ee762ff1a71b898e63a` | ROS 2 Humble plugin tarball (`amd64`) |
| `ros2-pb-plugin-jazzy-amd64.tar.gz` | `2,142,010 B` (2.04 MiB) | `90763ce9708786fc2f5faad2f8005e5ec7a634ad199f62e41b5023b97c4c5829` | ROS 2 Jazzy plugin tarball (`amd64`) |
| `ros2-pb-plugin-lyrical-amd64.tar.gz` | `2,141,432 B` (2.04 MiB) | `d6b4d358b7880c6bdeab6c6be65962eac7989a09dca8ee7a67019692e6cf2fc3` | ROS 2 Lyrical plugin tarball (`amd64`) |

* **TLS vs zero-crate builds:** The release binaries above are compiled with `--features tls` (`rustls@0.23.49`, `ring@0.17.14`, `webpki-roots@0.26.11`, `rustls-pemfile@2.2.0`), enabling native `https://` with strict certificate validation and `--ca-cert <pem>` / `SSL_CERT_FILE` support. Building with `--no-default-features` yields a pure Rust `std`-only binary (`external_crates: 0`). `pb audit sbom` reports the truthful crate count for whichever build is executed (`4` for TLS release binaries, `0` for `std`-only builds).
* **SBOM crate version note:** `pb --version` and `pb-unpack --version` report `1.1.0`. Because `Cargo.toml` is kept SHA-256 frozen across `v1.0.0 -> v1.1.0` to enforce zero codec regression, `pb audit sbom` emits `pkg:cargo/pb@1.0.0` paired with the live `v1.1.0` binary's exact SHA-256.

Verify installed `.deb`:
```bash
sudo dpkg -i pb_1.1.0_amd64.deb   # or pb_1.1.0_arm64.deb
pb --version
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
  * ROS 2 `rosbag2_storage` plugin (`deploy/ros2_storage_pb/`), CI-verified on Humble, Jazzy, and Lyrical (`amd64`) with `$ORIGIN` RPATH resolution and live `ros2 bag record -s pb` -> `PBF3` -> `MCAP` round-trip tests.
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

### 2. Native ARM64 Benchmark (4-core Neoverse-N2, `ubuntu-24.04-arm`, `v1.1.0`)

Measured natively on GitHub Actions `ubuntu-24.04-arm` (`4` vCPUs, ARM Neoverse-N2) using `pb_1.1.0_arm64.deb` and `pb-unpack-arm64` on real `MOLAorg/greenbot-dataset` (`2022-10-26_2.mcap`, `704,531,592 B` / `671.89 MiB` uncompressed):

| Mode | `.pbf` Size | Ratio | 3-Run Median Pack / Unpack | Pack / Unpack Peak RSS |
| --- | ---: | ---: | ---: | ---: |
| `lossless` (balanced) | `165.95 MiB` (`174,006,453 B`) | `4.05x` | `214.1` / `582.5 MiB/s` | `435.1` / `396.1 MiB` |
| `Q1 1mm` (balanced) | `71.64 MiB` (`75,116,912 B`) | `9.38x` | `500.7` / `1007.3 MiB/s` | `407.0` / `538.6 MiB` |

* **Bounded-RAM Unpack Parity (Q1 1mm):** `pb fleet unpack` unbounded (`0.67 s`, `557.79 MiB` RSS) matched exact SHA-256 against `pb fleet unpack --max-ram 64M` (`5.06 s`, `142.85 MiB` RSS), `pb fleet unpack --profile edge` (`4.14 s`, `142.77 MiB` RSS), and `pb-unpack unpack --max-ram 64M` (`3.24 s`, `141.44 MiB` RSS).
* **Signed Materialize & Receipts:** `pb fleet materialize --max-ram 64M --ed25519-key <ephemeral>`, `pb fleet verify-receipt`, and `pb-unpack verify-receipt` all passed natively on `aarch64`.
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
# 1. Verify binary versions & pack/benchmark an MCAP bag (1mm bounded XYZ, non-XYZ bit-exact)
pb --version
pb-unpack --version
export PB_AUTH_KEY="$(openssl rand -hex 32)"
pb fleet bench recording.mcap --precision 1mm --level balanced --window 5s
pb fleet pack recording.mcap recording.pbf --precision 1mm --auth-key "$PB_AUTH_KEY"

# 2. Bounded-RAM unpack & zero-lock-in offline restore (pb or standalone pb-unpack)
pb fleet unpack recording.pbf restored.mcap --max-ram 64M --profile edge --auth-key "$PB_AUTH_KEY" --require-auth
pb-unpack verify recording.pbf --max-ram 64M --auth-key "$PB_AUTH_KEY" --require-auth
pb-unpack unpack recording.pbf restored_offline.mcap --max-ram 64M --auth-key "$PB_AUTH_KEY" --require-auth

# 3. Signed materialization back to standard MCAP with verifiable Ed25519 receipt
pb keygen --out-priv bot1.key --out-pub bot1.pub
pb fleet materialize recording.pbf materialized.mcap --max-ram 64M \
  --auth-key "$PB_AUTH_KEY" --require-auth --ed25519-key bot1.key
pb-unpack verify-receipt materialized.mcap materialized.mcap.pb_receipt.json --pubkey bot1.pub --pbf recording.pbf

# 4. Native ROS 2 recording directly to PBF3 (Humble / Jazzy / Lyrical amd64)
sudo dpkg -i ros-humble-rosbag2-storage-pb_1.1.0_amd64.deb  # or jazzy / lyrical
source /opt/ros/humble/setup.bash
ros2 bag record -s pb -o ./pb_bag /ouster/points

# 5. Stream directly into Foxglove Studio (zero unpack) or run Fleet Hub / Edge Watcher
pb fleet serve recording.pbf --bind 127.0.0.1 --port 8765 --auth-key "$PB_AUTH_KEY"
pb hub serve ./hub_data --bind 127.0.0.1 --port 8787 \
  --admin-token-file admin.tok --auditor-token-file audit.tok \
  --require-robot-sig --robot-keys-dir ./robot_keys --auto-mcap --max-ram 64M
pb fleet watch ./ros_bags --out-dir ./archive --max-disk 20G \
  --ed25519-key bot1.key --robot-id bot1 \
  --s3-endpoint https://minio.internal:9000 --ca-cert /etc/ssl/certs/internal-ca.pem \
  --s3-bucket fleet-logs --s3-region us-east-1

# 6. Export compliance evidence & independently inspect container framing
python3 open_reader/pbf_inspect.py recording.pbf
pb audit export ./incidents/inc_01 --out dossier.html --ledger ./archive/compliance_ledger.jsonl --pubkey bot1.pub --include-mcap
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
## Verification & Testing (v1.1.0)

- **Core release test suites (`0` compiler warnings):** **143/143** (`no-default-features`), **144/144** (`eval`), **144/144** (`tls`), plus CLI and `pb-unpack` parity suites -- all passing.
- **ROS 2 LTS Storage Plugin CI (Humble / Jazzy / Lyrical, `amd64`):** Live `colcon build`, `$ORIGIN` RPATH verification (no `LD_LIBRARY_PATH`), `pluginlib` discovery, and `ros2 bag record -s pb` -> `PBF3` -> `pb-unpack verify` -> `MCAP v0` exact message-count round-trip -- all 3 LTS distros green.
- **Native ARM64 CI (`ubuntu-24.04-arm`, Neoverse-N2):** 3-run median Greenbot benchmarks, bounded-RAM SHA-256 unpack parity (`pb` vs `pb-unpack`), and Ed25519 receipt verification -- all passing.
- **Untrusted-input security testing (ASan):** **5,058,552 executions** across 4 parser boundaries (`PBF3`, ROS CDR, Stage-2 lanes, Fleet Hub HTTP) -- **0 remaining crashes or OOMs**.
- **Artifact integrity:** Verify all binaries against `SHA256SUMS.txt` and inspect or unpack `.pbf` archives offline via `open_reader/pbf_inspect.py` or stripped, zero-DRM `pb-unpack`.

---
## Known Limitations (Transparency Note)

* **Edge Jetson & depth hardware benchmarks:** Native ARM64 throughput is verified on a 4-core Neoverse-N2 server runner (`ubuntu-24.04-arm`); physical NVIDIA Jetson Orin hardware benchmarks and real RealSense/Orbbec depth bags have not yet been measured.
* **ROS 2 CLI preset extension & ARM64 ROS containers:** `rosbag2_storage_pb` is live CI-tested on Humble, Jazzy, and Lyrical (`amd64`), including the Jazzy/Lyrical `'n'`/`'none'` preset fallback; a Python `ros2bag.storage_plugin_cli_extension` (to list `pb` presets in `--help`) and native `arm64` ROS 2 container builds are planned next.
* **Independent inspector scope:** `open_reader/pbf_inspect.py` verifies container framing, CRC32, `sha256_8`, and HMAC-SHA256 only — it does not decompress sensor payloads.
* **Crypto on ARM64:** `sha256.rs` uses portable scalar SHA-256 on `aarch64` (ARMv8 Crypto Extension intrinsics not yet added).
