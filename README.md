# Project Binary (`pb`) — v1.0.0

**1.2 MB zero-dependency Rust compliance black box & multi-robot Fleet Hub for ROS 2 / MCAP fleets ahead of the EU Machinery Regulation (EU) 2023/1230 deadline (Jan 20, 2027).**

`pb` replaces fragile rosbag recording pipelines with crash-safe edge archiving, lossless LiDAR compression, automated incident capture, and cryptographically signed offline Audit Dossiers—shipped as a single static `.deb` for **Linux (x86_64)** and **NVIDIA Jetson (ARM64)**.

---

> **Live Forensic Proof:** [View Verified EU 2023/1230 Audit Dossier (Ouster LiDAR, Ed25519 + SHA-256)](https://aniketpile.github.io/pb/dossier.html) | [2-Minute Evaluation Guide](EVAL_QUICKSTART.md)

## Edge Storage, Durability & VLA Training Pipeline

### 1. LiDAR Compression & Throughput (`/ouster/points`, 50.02 MiB MCAP)
| Mode | Raw Size | Packed Size | Ratio | Reduction | Pack | Unpack | Integrity |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | :--- |
| **Lossless** | 50.02 MiB | 20.96 MiB | **2.39×** | 58.1% | 239.8 MB/s | 447.2 MB/s | `SHA-256 msgs exact` |
| **1mm Bounded (`--precision 1mm`)** | 50.02 MiB | 9.31 MiB | **5.37×** | **81.4%** | **285.7 MB/s** | **457.2 MB/s** | `max_err=0.500mm`, NaNs & non-XYZ exact |

*Why this matters on deployed fleets:* Real-world LiDAR hardware carries ±15–30 mm physical noise. Sub-millimeter (`≤0.5 mm`) bounded compression cuts Jetson NVMe wear and 4G/5G cellular upload bills by **more than 5×** while keeping lossless mode available for forensic archives.

### 2. Crash & Power-Loss Durability
* **17/17 injected `SIGKILL` (`kill -9`) hard-kill crashes** survived in a 60-second Linux chaos soak (35/35 `.pbf` clips intact with verified SHA-256 hash chains).
* **POSIX `fsync` durability:** Watch daemon commits, Fleet Hub uploads, incident bundles, triggers, and audit ledgers enforce `sync_all()` (`fsync`) → atomic `rename()` → parent-directory `sync_all()`.

### 3. Zero-Glue Field-Failure → VLA / LeRobot Episode Export
`pb fleet export` converts captured `.pbf` incident windows directly into synchronized training episodes in **261 ms** (`10 fps`, `0 dropped`, monotonic timestamps), emitting `episode_manifest.json`, `timestamps.npy`, `frames.jsonl`, raw topic binaries, and a ready-to-run `load_episode.py` loader—no custom Python bag-ETL scripts required.
## Verified v1.0.0 Capabilities

* **2.39× Lossless LiDAR Compression:** Custom zero-dependency SIMD codec for ROS 2 / MCAP `PointCloud2` and IMU telemetry without dropping a single bit.
* **SIGKILL Crash-Safe Logging:** Verified in a 60-second Linux chaos soak—survived **17 injected `SIGKILL` power-cut crashes** with **35/35** hash-chain verified `.pbf` clips.
* **Ed25519 Offline Audit Dossiers (RFC 8032):** Tamper-evident SHA-256 hash chains and Ed25519-signed incident bundles mapped to **EU 2023/1230** (§1.1.9, §1.2.1f, §1.2.1b), verifiable offline via `pb audit verify`.
* **Lightweight Multi-Robot Fleet Hub:** Automated topic/watchdog incident triggers and built-in RBAC (`unauth=401`, `auditor=200`, `robot=403`) running at **~2.2 MB** (`2,352 KiB`) peak RAM.
* **Fast Topic & Time Slicing:** Extract exact topics and nanosecond incident windows directly from compressed `.pbf` archives without full decompression.
* **Zero External Runtime Dependencies:** Single self-contained Rust binary with bounded RAM—no Python, Docker, or external database required on the robot.

---

## Verified Chaos Soak Summary (Linux)

| Metric | Verified Result |
| :--- | :--- |
| Duration | 60s continuous edge capture |
| Valid `.pbf` clips produced | 35 / 35 (`PASS` hash-chain) |
| Injected `SIGKILL` crashes survived | 17 |
| Ed25519 ledger & incident verification | `PASS` (offline verified) |
| Fleet Hub RBAC enforcement | `PASS` (`401` / `200` / `403`) |
| Peak Fleet Hub RAM (`VmHWM`) | 2,352 KiB (~2.2 MB) |

---

## Request a v1.0.0 Evaluation Build (`.deb`)

`pb` v1.0.0 source is commercial/private. Evaluation `.deb` builds for **Ubuntu Linux (x86_64)** and **NVIDIA Jetson (ARM64)** are available for European robotics OEMs and fleet teams benchmarking ahead of Jan 20, 2027.

* **Contact:** [Aniket Pile on LinkedIn](https://www.linkedin.com/in/aniket-pile)
