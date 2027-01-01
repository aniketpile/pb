# Project Binary (`pb` v1.1.0) -- 2-Minute Evaluation Guide

Robotics MCAP black box, bounded-lossy & lossless LiDAR/sensor compression, zero-DRM offline unpacker (`pb-unpack`), ROS 2 storage plugin, dead-zone Fleet Hub, and RFC 8032 Ed25519 compliance dossiers supporting **EU Machinery Regulation (EU) 2023/1230** (Annex III Section 1.1.9 & Section 1.2.1(f)).

## Verified v1.1.0 Specifications

| Metric | Verified Result |
| --- | --- |
| Release binary crates (`--features tls`) | **4 direct TLS crates** (`rustls`, `ring`, `webpki-roots`, `rustls-pemfile`); **0 crates** (`std`-only) when built with `--no-default-features` |
| Core release unit tests | **143/143** (`std`), **144/144** (`eval`), **144/144** (`tls`), plus CLI & `pb-unpack` parity suites (`0` warnings) |
| Untrusted-input ASan fuzzing | **5,058,552 executions** across 4 parser boundaries (`0` crashes, `0` OOMs) |
| Static Linux `.deb` size (`--features tls`) | **2.23 MiB** (`pb_1.1.0_amd64.deb`) / **2.03 MiB** (`pb_1.1.0_arm64.deb`) |
| Standalone zero-DRM unpacker (`pb-unpack`) | **1.53 MiB** (`amd64`), **1.26 MiB** (`arm64`), **1.19 MiB** (`Windows`) |
| Native ARM64 (`ubuntu-24.04-arm`, Greenbot Q1 1mm) | **9.38x** (`71.64 MiB`), **500.7 MiB/s** pack / **1007.3 MiB/s** unpack; `--max-ram 64M` peak RSS **141.4--142.9 MiB** (exact SHA-256 parity) |
| ROS 2 `rosbag2_storage` plugin CI (`amd64`) | **Humble, Jazzy, Lyrical** green (`colcon build`, `$ORIGIN` RPATH, live `ros2 bag record -s pb` -> `PBF3` -> `MCAP` round-trip) |
| `pb hub serve` peak RSS (`VmHWM`) | **2.2 MiB** |
| Chaos soak survival (`kill -9` / `SIGKILL`) | **17 / 17 crashes survived** (chain + ledger verified) |
| Cryptography | Hardware-accelerated SHA-256 / HMAC-SHA256 + clean-room SHA-512 / RFC 8032 Ed25519 |

---

## 1. Install `pb` and `pb-unpack`

Download the `v1.1.0` artifacts and `SHA256SUMS.txt` from the GitHub Releases page, verify checksums, and install:

```bash
# Verify downloaded files before installing
sha256sum -c --ignore-missing SHA256SUMS.txt

# Ubuntu / Debian x86_64
sudo dpkg -i pb_1.1.0_amd64.deb

# ARM64 Linux (e.g. Neoverse / Jetson)
sudo dpkg -i pb_1.1.0_arm64.deb

# Verify versions & generate live CycloneDX 1.5 SBOM
pb --version
chmod +x ./pb-unpack && ./pb-unpack --version
pb audit sbom --out pb.sbom.json
```

*(Note: `pb audit sbom` emits `pkg:cargo/pb@1.0.0` paired with the live `v1.1.0` binary SHA-256 because `Cargo.toml` is kept SHA-256 frozen across `v1.0.0 -> v1.1.0` to guarantee zero codec regression.)*

---

## 2. Generate Keys

Create an Ed25519 robot signing keypair and a symmetric HMAC auth key for chunk authentication:

```bash
mkdir -p ./pb_eval && cd ./pb_eval
pb keygen --out-priv robot.key --out-pub robot.pub
openssl rand -hex 32 > auth.key
export PB_AUTH_KEY="$(cat auth.key)"
```

---

## 3. Benchmark, Pack & Bounded-RAM / Zero-DRM Unpack

Measure compression ratio, throughput, and memory on your own ROS 2 `.mcap` recording (LiDAR, camera, IMU):

```bash
# Benchmark without writing an archive (add --precision 1mm for bounded XYZ quantization)
pb fleet bench sample.mcap --level balanced --window 5s

# Pack into an authenticated .pbf archive
pb fleet pack sample.mcap clip1.pbf --precision 1mm --level balanced --window 5s --auth-key "$PB_AUTH_KEY"

# Inspect header & verify chunk/hash-chain integrity
pb fleet info clip1.pbf --auth-key "$PB_AUTH_KEY" --require-auth
pb fleet verify-chain clip1.pbf --auth-key "$PB_AUTH_KEY"

# Bounded-RAM unpack for 8 GB edge boards (exact SHA-256 parity with unbounded unpack)
pb fleet unpack clip1.pbf restored_edge.mcap --max-ram 64M --profile edge --auth-key "$PB_AUTH_KEY" --require-auth

# Independent offline verification & unpack via zero-DRM pb-unpack
./pb-unpack verify clip1.pbf --max-ram 64M --auth-key-file auth.key --require-auth
./pb-unpack unpack clip1.pbf restored_offline.mcap --max-ram 64M --auth-key-file auth.key --require-auth
```

### Signed Materialization (`.pbf` -> Standard `.mcap` + Ed25519 Receipt)

```bash
pb fleet materialize clip1.pbf materialized.mcap --max-ram 64M \
  --auth-key-file auth.key --require-auth --ed25519-key robot.key
./pb-unpack verify-receipt materialized.mcap materialized.mcap.pb_receipt.json \
  --pubkey robot.pub --pbf clip1.pbf
```

*(For targeted topic/time extraction without full unpack, use `pb fleet slice clip1.pbf --topic /your/topic --start-ns <T1> --end-ns <T2> --out slice.mcap --auth-key "$PB_AUTH_KEY" --require-auth`.)*

---

## 4. Direct ROS 2 Recording (`ros2 bag record -s pb`, `amd64`)

Install the precompiled ROS 2 LTS plugin `.deb` matching your distro (`humble`, `jazzy`, or `lyrical`):

```bash
sudo dpkg -i ros-humble-rosbag2-storage-pb_1.1.0_amd64.deb  # or jazzy / lyrical
source /opt/ros/humble/setup.bash
ros2 bag record -s pb -o ./pb_ros_bag /ouster/points
```

---

## 5. Test Hard Crash Recovery (`SIGKILL`)

Simulate a sudden power cut by truncating or killing a write mid-stream, then recover the intact prefix:

```bash
cp clip1.pbf crashed.pbf
truncate -s -4096 crashed.pbf

pb fleet recover crashed.pbf recovered.pbf --auth-key-file auth.key
pb fleet info recovered.pbf --auth-key "$PB_AUTH_KEY"
```

---

## 6. Extract, Sign & Export an Offline Audit Dossier

Extract a pre/post incident window, sign it with Ed25519, record it in an append-only ledger, and render a standalone offline HTML dossier (with optional standard `.mcap` bundle via `--include-mcap`):

```bash
mkdir -p ./archive ./incidents
cp clip1.pbf ./archive/

# Replace <T_NS> with a timestamp in nanoseconds inside your recording
pb fleet incident ./archive \
  --at-ns <T_NS> --pre-sec 60 --post-sec 60 \
  --id inc-001 --reason "evaluation-test" \
  --out-dir ./incidents/inc-001 \
  --auth-key-file auth.key \
  --ed25519-key robot.key \
  --robot-id eval-01 --software-version 1.1.0

# Offline cryptographic verification
pb audit verify ./incidents/inc-001 --pubkey robot.pub

# Append to compliance ledger & verify ledger chain
pb audit log-event compliance_ledger.jsonl \
  --ed25519-key robot.key --robot-id eval-01 \
  --kind incident_review --actor eval-engineer \
  --software-version 1.1.0 --detail "Evaluation dossier check"
pb audit verify-ledger compliance_ledger.jsonl --pubkey robot.pub

# Export standalone offline HTML Audit Dossier
pb audit export ./incidents/inc-001 \
  --out inc-001-dossier.html \
  --ledger compliance_ledger.jsonl \
  --pubkey robot.pub --include-mcap
```

---

## 7. Optional: Fleet Hub (`--auto-mcap`), Foxglove Replay & LeRobot Export

```bash
# Run the dead-zone Fleet Hub (~2.2 MiB peak RSS) with optional automatic .mcap materialization
openssl rand -hex 16 > admin.token
openssl rand -hex 16 > robot.token
openssl rand -hex 16 > auditor.token
pb hub serve ./hub_data --bind 127.0.0.1 --port 8787 \
  --admin-token-file admin.token \
  --robot-token-file robot.token \
  --auditor-token-file auditor.token \
  --auto-mcap --max-ram 64M

# Replay an archive locally over HTTP/WebSocket (Foxglove Studio, zero unpack)
pb fleet serve clip1.pbf --bind 127.0.0.1 --port 8765 --rate 1.0 --no-loop --auth-key-file auth.key

# Export synchronized LeRobot-ready episode frames
pb fleet export ./incidents/inc-001 --out-dir ./episode_001 --fps 10 --max-skew-ms 100 --auth-key-file auth.key
```

For continuous robot deployment, use `pb fleet watch <watch_dir>` with `--out-dir`, `--incident-dir`, `--max-disk`, `--ed25519-key`, `--ledger`, `--hub-url`, `--robot-id`, and `--hub-token-file` (see `README.md` for the full production command).

---

## Commercial Licensing & Custom Benchmarks

For commercial fleet deployment, custom integrations, source escrow, NDA inquiries, or a benchmark on an anonymized `.mcap` clip from your fleet:

- **Contact:** Aniket Pile (`pileaniket5@gmail.com`)
- **LinkedIn:** https://www.linkedin.com/in/aniket-pile