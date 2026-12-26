# pb

**Zero-dependency Rust engine for lossless robotics MCAP & LiDAR `PointCloud2` compression.**

`pb` packs ROS/MCAP sensor logs (`/livox/lidar`, `/livox/imu`, compressed camera streams, and general topics) into `.pbf` archives—delivering stronger lossless compression than stock MCAP-Zstd alongside forensic-grade crash recovery, topic/time slicing, and HMAC-SHA256 chain authentication.

## Key Capabilities

- **Better Lossless Compression:** Outperforms stock MCAP-Zstd by **12–30%** on real robotics LiDAR and IMU telemetry without dropping a single bit.
- **High Throughput:** Reaches up to **1.45 GB/s** in-RAM throughput with zero external crates.
- **Forensic Crash Recovery:** `pb fleet recover` salvages valid telemetry from truncated or power-loss `.pbf` files.
- **Tamper-Evident Chains:** Hardware-accelerated **SHA-256 / HMAC** authentication (`--auth-key`, `--prev-hash`, `verify-chain`) across multi-clip fleet recordings.
- **Fast Topic & Time Slicing:** Extract specific topics and nanosecond time windows directly from compressed `.pbf` archives without full decompression.
- **Zero Dependencies:** Ships as a single self-contained native binary with bounded RAM (`--max-ram 64M`).

## Verified Benchmarks

| Dataset | Compression Ratio | Notes |
| :--- | :---: | :--- |
| Real Livox LiDAR + IMU MCAP | **1.655×** | Lossless, 12–30% smaller than stock MCAP-Zstd |
| Synthetic Pattern Telemetry | **176.497×** | Lossless columnar + predictive encoding |
| In-RAM Engine Throughput | **1.45 GB/s** | Release build (`pb fleet bench --in-ram`) |

## Download & Verify

Prebuilt static binaries are available on the **[Releases](https://github.com/aniketpile/pb/releases)** page.

Verify your download against `SHA256SUMS.txt` before running:

```bash
# Linux / macOS
sha256sum -c SHA256SUMS.txt

# Windows (PowerShell)
Get-FileHash .\pb.exe -Algorithm SHA256
