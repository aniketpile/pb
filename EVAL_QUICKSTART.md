# Project Binary (`pb` v1.0.0) — 2-Minute Evaluation Guide

Zero-dependency Rust robotics black box, MCAP/LiDAR compression, dead-zone Fleet Hub, and RFC 8032 Ed25519 compliance dossiers targeting **EU Machinery Regulation (EU) 2023/1230** (Annex III §1.1.9 & §1.2.1(f)).

## Verified v1.0 Specifications

| Metric | Verified Result |
|---|---|
| External Rust crates | **0** (`std` only) |
| Release unit tests | **101 / 101 passing** (Windows + Linux, 0 warnings) |
| Static Linux `.deb` size | **1.3 MB** (`amd64`) / **1.2 MB** (`arm64`) |
| `pb hub serve` peak RSS (`VmHWM`) | **2.2 MiB** |
| Chaos soak survival (`kill -9` / `SIGKILL`) | **17 / 17 crashes survived** (chain + ledger verified) |
| Cryptography | Hardware-accelerated SHA-256 / HMAC-SHA256 + clean-room SHA-512 / RFC 8032 Ed25519 |

---

## 1. Install the Evaluation `.deb`

Pick the build for your target Linux machine (`x86_64` or NVIDIA Jetson `arm64`):

```bash
# Ubuntu / Debian x86_64
sudo dpkg -i pb_*_amd64.deb

# NVIDIA Jetson / ARM64
sudo dpkg -i pb_*_arm64.deb

# Verify install & binary size
which pb && ls -lh "$(which pb)"
pb --help | head -n 5
```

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

## 3. Benchmark & Pack a Sample `.mcap`

Measure compression ratio, throughput, and memory on your own ROS 2 `.mcap` recording (LiDAR, camera, IMU):

```bash
# Benchmark without writing an archive (add --precision 1mm for precision-bounded mode)
pb fleet bench sample.mcap --level balanced --window 5s

# Pack into an authenticated .pbf archive
pb fleet pack sample.mcap clip1.pbf --level fast --window 5s --auth-key "$PB_AUTH_KEY"

# Inspect header & verify chunk/hash-chain integrity
pb fleet info clip1.pbf --auth-key "$PB_AUTH_KEY" --require-auth
pb fleet verify-chain clip1.pbf --auth-key "$PB_AUTH_KEY"

# Round-trip unpack back to standard MCAP
pb fleet unpack clip1.pbf restored.mcap --auth-key "$PB_AUTH_KEY" --require-auth
```

*(For targeted topic/time extraction without full unpack, use `pb fleet slice clip1.pbf --topic /your/topic --start-ns <T1> --end-ns <T2> --out slice.mcap --auth-key "$PB_AUTH_KEY" --require-auth`.)*

---

## 4. Test Hard Crash Recovery (`SIGKILL`)

Simulate a sudden power cut by truncating or killing a write mid-stream, then recover the intact prefix:

```bash
# Example: simulate a truncated/crashed archive
cp clip1.pbf crashed.pbf
truncate -s -4096 crashed.pbf

# Recover valid frames and verify chain continuity
pb fleet recover crashed.pbf recovered.pbf --auth-key-file auth.key
pb fleet info recovered.pbf --auth-key "$PB_AUTH_KEY"
```

---

## 5. Extract, Sign & Export an Offline Audit Dossier

Extract a pre/post incident window, sign it with Ed25519, record it in an append-only ledger, and render a standalone offline HTML dossier:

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
  --robot-id eval-01 --software-version 1.0.0

# Offline cryptographic verification
pb audit verify ./incidents/inc-001 --pubkey robot.pub

# Append to compliance ledger & verify ledger chain
pb audit log-event compliance_ledger.jsonl \
  --ed25519-key robot.key --robot-id eval-01 \
  --kind incident_review --actor eval-engineer \
  --software-version 1.0.0 --detail "Evaluation dossier check"
pb audit verify-ledger compliance_ledger.jsonl --pubkey robot.pub

# Export standalone offline HTML Audit Dossier
pb audit export ./incidents/inc-001 \
  --out inc-001-dossier.html \
  --ledger compliance_ledger.jsonl \
  --pubkey robot.pub
```

---

## 6. Optional: Run the Edge Daemon, Replay Server & Fleet Hub

```bash
# Run the dead-zone Fleet Hub (~2.2 MiB peak RSS)
openssl rand -hex 16 > admin.token
openssl rand -hex 16 > robot.token
openssl rand -hex 16 > auditor.token
pb hub serve ./hub_data --bind 127.0.0.1 --port 8787 \
  --admin-token-file admin.token \
  --robot-token-file robot.token \
  --auditor-token-file auditor.token

# Replay an archive locally over HTTP/WebSocket
pb fleet serve clip1.pbf --bind 127.0.0.1 --port 8765 --rate 1.0 --no-loop --auth-key-file auth.key

# Export synchronized LeRobot-ready episode frames
pb fleet export ./incidents/inc-001 --out-dir ./episode_001 --fps 10 --max-skew-ms 100 --auth-key-file auth.key
```

For continuous robot deployment, use `pb fleet watch <watch_dir>` with `--out-dir`, `--incident-dir`, `--max-disk`, `--ed25519-key`, `--ledger`, `--hub-url`, `--robot-id`, and `--hub-token-file` (see `README.md` for the full production command).

---

## Evaluation Builds & Custom Benchmarks

To request the evaluation `.deb` for your target kernel (`amd64` / Jetson `arm64`) or a compression/recovery benchmark on an anonymized `.mcap` clip from your fleet:

- **Contact:** Aniket Pile (`pile123aniket@gmail.com`)
- **LinkedIn:** https://www.linkedin.com/in/aniket-pile