# Project Binary (`pb`) — v1.0.0

**1.2 MB zero-dependency Rust compliance black box & multi-robot Fleet Hub for ROS 2 / MCAP fleets ahead of the EU Machinery Regulation (EU) 2023/1230 deadline (Jan 20, 2027).**

`pb` replaces fragile rosbag recording pipelines with crash-safe edge archiving, lossless LiDAR compression, automated incident capture, and cryptographically signed offline Audit Dossiers—shipped as a single static `.deb` for **Linux (x86_64)** and **NVIDIA Jetson (ARM64)**.

---

> **Live Forensic Proof:** [View Verified EU 2023/1230 Audit Dossier (Ouster LiDAR, Ed25519 + SHA-256)](https://aniketpile.github.io/pb/dossier.html) | [2-Minute Evaluation Guide](EVAL_QUICKSTART.md)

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
