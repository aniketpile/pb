# Project Binary (`pb` v1.0.0) — Real-Data 10-Run Benchmark Report

Raw, unedited benchmark measurements from the final packaged `pb_1.0.0_amd64.deb` binary (`--features tls`) run on native Linux `/tmp` inside WSL2 (`x86_64`). No estimates, no dropped outliers, no cherry-picked runs.

## 1. Environment & Binary Provenance

| Item | Value |
| --- | --- |
| Kernel / OS | `Linux-6.6.114.1-microsoft-standard-WSL2-x86_64-with-glibc2.43` |
| CPU | `13th Gen Intel(R) Core(TM) i5-1334U` (12 logical CPUs) |
| Package | `pb_1.0.0_amd64.deb` (`SHA-256: 65d647a0df7da6f2849ebb2f5c37c6fb6cbff3b1806b5d010bd405b0c85b86d7`, Sprint 5.1 rebuild; Sprint 5 baseline runs 3.1–3.2 used `08107a68ae09f7ac431f09cf0b821bfc3b3e874f79d696e035b05039fd97d06b`, verified byte-identical on `realistic_50mb.mcap`) |
| Extracted `pb` binary | `SHA-256: 97f631f1f748fd05102bbb9fbcffcf5216ba872ffb63c0dd8dfebcd5828d0c8b` (static `x86_64-unknown-linux-musl`, `--features tls`, 4 TLS crates) |
| `zstd` | `*** Zstandard CLI (64-bit) v1.5.7, by Yann Collet ***` |
| `lz4` | `*** lz4 v1.10.0 64-bit multithread, by Yann Collet ***` |
| `cloudini_rosbag_converter` | `1.6.0` (AppImage extracted to `/tmp`, default `-r 0.001 -m zstd --encoding-version 6`) |

## 2. Dataset Provenance

| Bag | Type | Size | Input Compression | SHA-256 | Source |
| --- | --- | ---: | --- | --- | --- |
| `realistic_50mb.mcap` | Synthetic parity | `52,444,990 B` (50.02 MiB) | `uncompressed` | `24df473e3e02a0de39fd523fcd73f102e11dc7384c935a56a4de362c32b6e82f` | `bench_data/realistic_50mb.mcap` |
| `pivot_bev_orbit_area_5.mcap` | Real public bag | `77,715,503 B` (74.12 MiB) | `zstd` | `9e759a3c831ccac3f3ff261a9c8cf9f46fb3971a86a8d6778882e723b2704c75` | `https://huggingface.co/datasets/Voxel51/PIVOT-mcap/resolve/main/data/bev_orbit_area-5.mcap` |
| `robotis_ev_button_push.mcap` | Real public bag | `161,721,114 B` (154.23 MiB) | `uncompressed` | `d3ed7893ce5c4e539e5b81fddd670089056df693085cdeea771e45548ccc7bad` | `https://huggingface.co/datasets/RobotisAI/evButtonPush-260608-0-MCAP/resolve/main/0/0_0.mcap` |

### Topics & Schemas

**`realistic_50mb.mcap`** (`1` topics):

| Channel | Topic | Schema | Schema Encoding | Message Encoding |
| ---: | --- | --- | --- | --- |
| 1 | `/ouster/points` | `sensor_msgs/msg/PointCloud2` | `ros2msg` | `cdr` |

**`pivot_bev_orbit_area_5.mcap`** (`7` topics):

| Channel | Topic | Schema | Schema Encoding | Message Encoding |
| ---: | --- | --- | --- | --- |
| 1 | `/map/sparse_pointcloud` | `foxglove.PointCloud` | `protobuf` | `protobuf` |
| 2 | `/camera_measured/image_raw` | `foxglove.CompressedImage` | `protobuf` | `protobuf` |
| 3 | `/camera_measured/calibration` | `foxglove.CameraCalibration` | `protobuf` | `protobuf` |
| 4 | `/tf` | `foxglove.FrameTransform` | `protobuf` | `protobuf` |
| 5 | `/camera_colmap/calibration` | `foxglove.CameraCalibration` | `protobuf` | `protobuf` |
| 6 | `/pose_error` | `pivot_pose_error` | `jsonschema` | `json` |
| 7 | `/pose_error/line` | `foxglove.SceneUpdate` | `protobuf` | `protobuf` |

**`robotis_ev_button_push.mcap`** (`6` topics):

| Channel | Topic | Schema | Schema Encoding | Message Encoding |
| ---: | --- | --- | --- | --- |
| 1 | `/camera/cam_wrist/color/image_rect_raw/compressed` | `sensor_msgs/msg/CompressedImage` | `ros2msg` | `cdr` |
| 2 | `/camera/cam_top/color/image_raw/compressed` | `sensor_msgs/msg/CompressedImage` | `ros2msg` | `cdr` |
| 3 | `/camera/cam_belly/color/image_raw/compressed` | `sensor_msgs/msg/CompressedImage` | `ros2msg` | `cdr` |
| 4 | `/joint_states` | `sensor_msgs/msg/JointState` | `ros2msg` | `cdr` |
| 5 | `/leader/joint_states` | `sensor_msgs/msg/JointState` | `ros2msg` | `cdr` |
| 6 | `/tf` | `tf2_msgs/msg/TFMessage` | `ros2msg` | `cdr` |

## 3. Detailed 10-Run Results

### 3.1 `realistic_50mb.mcap` — Synthetic Ouster OS1 PointCloud2 (regression parity)

#### Raw 10 Runs (`pb fleet bench --precision 1mm --level balanced --window 5s`)

| Run | LL Packed | LL Ratio | LL Pack MB/s | LL Unpack MB/s | Q1mm Packed | Q1mm Ratio | Q1mm Pack MB/s | Q1mm Unpack MB/s | Q1mm Verification |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| 1 | `20.96 MiB` | 2.39x | 181.8 | 423.0 | `9.31 MiB` | 5.37x | 262.5 | 397.4 | `PASS (max_err=0.500mm, qnan=398589, esc=0, non-XYZ exact)` |
| 2 | `20.96 MiB` | 2.39x | 163.1 | 466.6 | `9.31 MiB` | 5.37x | 336.9 | 424.0 | `PASS (max_err=0.500mm, qnan=398589, esc=0, non-XYZ exact)` |
| 3 | `20.96 MiB` | 2.39x | 206.0 | 421.2 | `9.31 MiB` | 5.37x | 160.2 | 327.3 | `PASS (max_err=0.500mm, qnan=398589, esc=0, non-XYZ exact)` |
| 4 | `20.96 MiB` | 2.39x | 221.2 | 473.2 | `9.31 MiB` | 5.37x | 182.8 | 429.3 | `PASS (max_err=0.500mm, qnan=398589, esc=0, non-XYZ exact)` |
| 5 | `20.96 MiB` | 2.39x | 97.6 | 244.7 | `9.31 MiB` | 5.37x | 209.9 | 266.8 | `PASS (max_err=0.500mm, qnan=398589, esc=0, non-XYZ exact)` |
| 6 | `20.96 MiB` | 2.39x | 169.4 | 412.0 | `9.31 MiB` | 5.37x | 270.7 | 357.8 | `PASS (max_err=0.500mm, qnan=398589, esc=0, non-XYZ exact)` |
| 7 | `20.96 MiB` | 2.39x | 190.5 | 440.3 | `9.31 MiB` | 5.37x | 234.8 | 343.5 | `PASS (max_err=0.500mm, qnan=398589, esc=0, non-XYZ exact)` |
| 8 | `20.96 MiB` | 2.39x | 181.9 | 418.8 | `9.31 MiB` | 5.37x | 292.3 | 449.6 | `PASS (max_err=0.500mm, qnan=398589, esc=0, non-XYZ exact)` |
| 9 | `20.96 MiB` | 2.39x | 194.8 | 369.0 | `9.31 MiB` | 5.37x | 293.9 | 452.2 | `PASS (max_err=0.500mm, qnan=398589, esc=0, non-XYZ exact)` |
| 10 | `20.96 MiB` | 2.39x | 190.6 | 424.1 | `9.31 MiB` | 5.37x | 288.4 | 426.7 | `PASS (max_err=0.500mm, qnan=398589, esc=0, non-XYZ exact)` |

*Packed-size determinism across 10/10 runs:* lossless = **`True`** (`21,979,748 B`), quant (1mm) = **`True`** (`9,766,801 B`).

#### Throughput Summary (`MB/s` across 10 runs)

| Metric | Min | Median | Max | Mean | Stddev |
| --- | ---: | ---: | ---: | ---: | ---: |
| Lossless Pack | 97.6 | **186.2** | 221.2 | 179.7 | 33.3 |
| Lossless Unpack | 244.7 | **422.1** | 473.2 | 409.3 | 64.7 |
| Quant (1mm) Pack | 160.2 | **266.6** | 336.9 | 253.2 | 55.4 |
| Quant (1mm) Unpack | 266.8 | **410.7** | 452.2 | 387.5 | 61.3 |

#### Per-Topic Breakdown (`pb fleet info`)

```text
FLEET INFO: /tmp/pb_info_tmp.pbf | v3 | size=21979748 B | windows=2 (5s) | msgs=80 | auth=NONE | chain=NO | raw_exact=YES | time=0.167 ms
  TOPIC /ouster/points: msgs=80 | 52442320 -> 21978953 B (2.39x) | layout=CDR_PHYS | cdr=CDR_PC2(s=20)
```

#### Kernel `ru_maxrss` (`pb fleet pack --window 5s --level balanced`)

| `--max-ram` | Exit | `ru_maxrss` (KiB) | `ru_maxrss` (MiB) | `.pbf` Bytes |
| --- | ---: | ---: | ---: | ---: |
| `64M` | 0 | `132,908` | `129.79` | `21,979,748` |
| `32M` | 0 | `49,020` | `47.87` | `21,993,612` |
| `16M` | 0 | `32,500` | `31.74` | `22,000,729` |

#### Competitor Comparison (Single-Shot Baseline on Same Bag)

| Tool | Packed Bytes | Ratio (vs input file) | Encode MB/s | Decode MB/s | Verified |
| --- | ---: | ---: | ---: | ---: | --- |
| **`pb` lossless (10-run median)** | `21,979,748` | **2.39x** | 186.2 | 422.1 | SHA-256 msgs |
| **`pb` quant 1mm (10-run median)** | `9,766,801` | **5.37x** | 266.6 | 410.7 | max_err=0.500mm, non-XYZ exact |
| `zstd-1` | `36,210,092` | 1.45x | 417.1 | 481.1 | SHA-256 `True` |
| `zstd-3` | `35,626,978` | 1.47x | 198.5 | 405.9 | SHA-256 `True` |
| `zstd-9` | `35,060,696` | 1.50x | 39.0 | 371.9 | SHA-256 `True` |
| `lz4-1` | `45,802,570` | 1.15x | 747.2 | 730.0 | SHA-256 `True` |
| `lz4-9` | `40,933,334` | 1.28x | 113.4 | 901.8 | SHA-256 `True` |
| `cloudini-1.6.0` (`-c -y -f`, 1mm+zstd) | `10,846,857` | 4.84x | 443.4 | 235.6 | Output MCAP bytes: `35929430` (zstd-chunked by default) |

### 3.2 `pivot_bev_orbit_area_5.mcap` — Real: Voxel51 PIVOT-mcap drone (bev_orbit_area-5.mcap)

> **Note:** `pb fleet bench` detected Zstd-compressed MCAP chunks (`input=zstd`, `74.12 MiB` on-disk / `75.66 MiB` logical). Because `64.6 MiB` of the logical payload is already-compressed `foxglove.CompressedImage` frames inside Zstd chunks, both `pb` and `zstd`/`lz4` have little remaining entropy to remove.

#### Raw 10 Runs (`pb fleet bench --precision 1mm --level balanced --window 5s`)

| Run | LL Packed | LL vs Logic | LL vs Input | LL Pack MB/s | LL Unpack MB/s | Q1mm Packed | Q1mm vs Logic | Q1mm Pack MB/s | Q1mm Unpack MB/s | Status |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| 1 | `72.67 MiB` | 1.04x | 1.02x | 173.3 | 164.4 | `72.67 MiB` | 1.04x | 153.2 | 260.1 | `PASS (SHA-256 msgs exact)` |
| 2 | `72.67 MiB` | 1.04x | 1.02x | 174.8 | 385.6 | `72.67 MiB` | 1.04x | 242.6 | 442.0 | `PASS (SHA-256 msgs exact)` |
| 3 | `72.67 MiB` | 1.04x | 1.02x | 105.1 | 199.5 | `72.67 MiB` | 1.04x | 169.0 | 181.5 | `PASS (SHA-256 msgs exact)` |
| 4 | `72.67 MiB` | 1.04x | 1.02x | 150.8 | 336.6 | `72.67 MiB` | 1.04x | 237.8 | 411.6 | `PASS (SHA-256 msgs exact)` |
| 5 | `72.67 MiB` | 1.04x | 1.02x | 224.5 | 181.5 | `72.67 MiB` | 1.04x | 222.6 | 408.9 | `PASS (SHA-256 msgs exact)` |
| 6 | `72.67 MiB` | 1.04x | 1.02x | 204.8 | 395.3 | `72.67 MiB` | 1.04x | 232.8 | 291.5 | `PASS (SHA-256 msgs exact)` |
| 7 | `72.67 MiB` | 1.04x | 1.02x | 102.1 | 211.1 | `72.67 MiB` | 1.04x | 137.4 | 274.2 | `PASS (SHA-256 msgs exact)` |
| 8 | `72.67 MiB` | 1.04x | 1.02x | 196.1 | 314.4 | `72.67 MiB` | 1.04x | 206.4 | 414.9 | `PASS (SHA-256 msgs exact)` |
| 9 | `72.67 MiB` | 1.04x | 1.02x | 261.2 | 407.3 | `72.67 MiB` | 1.04x | 84.0 | 325.9 | `PASS (SHA-256 msgs exact)` |
| 10 | `72.67 MiB` | 1.04x | 1.02x | 131.0 | 225.5 | `72.67 MiB` | 1.04x | 288.5 | 440.9 | `PASS (SHA-256 msgs exact)` |

*Packed-size determinism across 10/10 runs:* lossless = **`True`** (`76,200,543 B`), quant (1mm) = **`True`** (`76,200,543 B`).

#### Throughput Summary (`MB/s` across 10 runs)

| Metric | Min | Median | Max | Mean | Stddev |
| --- | ---: | ---: | ---: | ---: | ---: |
| Lossless Pack | 102.1 | **174.1** | 261.2 | 172.4 | 51.5 |
| Lossless Unpack | 164.4 | **269.9** | 407.3 | 282.1 | 95.6 |
| Quant (1mm) Pack | 84.0 | **214.5** | 288.5 | 197.4 | 60.7 |
| Quant (1mm) Unpack | 181.5 | **367.4** | 442.0 | 345.1 | 90.8 |

#### Per-Topic Breakdown (`pb fleet info`)

```text
FLEET INFO: /tmp/pb_info_tmp.pbf | v3 | size=76200543 B | windows=1 (5s) | msgs=120 | auth=NONE | chain=NO | raw_exact=NO | time=0.189 ms
  TOPIC /map/sparse_pointcloud: msgs=1 | 14659934 -> 11542329 B (1.27x) | layout=CDR_PHYS | cdr=AUTO_STRIDE(s=16)
  TOPIC /camera_measured/image_raw: msgs=17 | 64630860 -> 64631848 B (1.00x) | layout=RAW
  TOPIC /camera_measured/calibration: msgs=17 | 5676 -> 294 B (19.31x) | layout=RAW
  TOPIC /tf: msgs=34 | 3157 -> 2978 B (1.06x) | layout=RAW
  TOPIC /camera_colmap/calibration: msgs=17 | 5642 -> 282 B (20.01x) | layout=RAW
  TOPIC /pose_error: msgs=17 | 1524 -> 409 B (3.73x) | layout=AUTO_COL+NUM
  TOPIC /pose_error/line: msgs=17 | 2256 -> 1855 B (1.22x) | layout=RAW
```

#### Kernel `ru_maxrss` (`pb fleet pack --window 5s --level balanced`)

| `--max-ram` | Exit | `ru_maxrss` (KiB) | `ru_maxrss` (MiB) | `.pbf` Bytes |
| --- | ---: | ---: | ---: | ---: |
| `64M` | 0 | `203,508` | `198.74` | `76,200,543` |
| `32M` | 0 | `60,008` | `58.60` | `76,203,672` |
| `16M` | 0 | `57,208` | `55.87` | `76,206,295` |

#### Competitor Comparison (Single-Shot Baseline on Same Bag)

| Tool | Packed Bytes | Ratio (vs input file) | Encode MB/s | Decode MB/s | Verified |
| --- | ---: | ---: | ---: | ---: | --- |
| **`pb` lossless (10-run median)** | `76,200,543` | **1.02x** | 174.1 | 269.9 | SHA-256 msgs |
| `zstd-1` | `77,717,296` | 1.00x | 774.1 | 2692.1 | SHA-256 `True` |
| `zstd-3` | `77,717,296` | 1.00x | 625.5 | 1746.6 | SHA-256 `True` |
| `zstd-9` | `77,717,296` | 1.00x | 291.3 | 2079.3 | SHA-256 `True` |
| `lz4-1` | `77,715,594` | 1.00x | 836.1 | 913.0 | SHA-256 `True` |
| `lz4-9` | `77,714,847` | 1.00x | 108.4 | 1027.5 | SHA-256 `True` |
| `cloudini-1.6.0` | N/A | - | - | - | `No PointCloud2 topic in bag` |

### 3.3 `robotis_ev_button_push.mcap` — Real: RobotisAI ROS 2 manipulator (evButtonPush)

#### Non-Monotonic Input Resolution (Sprint 5.1)

The input bag contains `2,016` non-monotonic `log_time` transitions across chunks while `pb fleet unpack` outputs strictly chronological order (`0` non-monotonic transitions). In Sprint 5, `pb fleet bench`'s sequential stream verifier exited `1` despite 100% bit-exact multiset parity. In **Sprint 5.1**, `verify_lossless_readers` and `verify_precision_readers` were updated to perform O(1)-RAM commutative 256-bit multiset verification (dual modular sum + XOR over keyed per-message SHA-256 + schema/channel metadata equality) whenever non-monotonic input order is detected. All **10 / 10** runs of `pb fleet bench` now exit **`0`**.

#### Raw 10 Runs (`pb fleet bench --precision 1mm --level balanced --window 5s`, Sprint 5.1)

| Run | Exit | LL Packed | LL Ratio | LL Pack MB/s | LL Unpack MB/s | Q1mm Packed | Q1mm Ratio | Q1mm Pack MB/s | Q1mm Unpack MB/s | Verification Status |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| 1 | 0 | `149.09 MiB` | 1.03x | 104.1 | 262.4 | `149.09 MiB` | 1.03x | 167.0 | 302.8 | `PASS (SHA-256 msgs exact, chronologically normalized from non-monotonic input)` |
| 2 | 0 | `149.09 MiB` | 1.03x | 141.3 | 254.2 | `149.09 MiB` | 1.03x | 162.1 | 349.3 | `PASS (SHA-256 msgs exact, chronologically normalized from non-monotonic input)` |
| 3 | 0 | `149.09 MiB` | 1.03x | 158.6 | 270.8 | `149.09 MiB` | 1.03x | 139.9 | 239.8 | `PASS (SHA-256 msgs exact, chronologically normalized from non-monotonic input)` |
| 4 | 0 | `149.09 MiB` | 1.03x | 163.6 | 294.9 | `149.09 MiB` | 1.03x | 153.0 | 312.8 | `PASS (SHA-256 msgs exact, chronologically normalized from non-monotonic input)` |
| 5 | 0 | `149.09 MiB` | 1.03x | 134.1 | 309.1 | `149.09 MiB` | 1.03x | 130.5 | 309.3 | `PASS (SHA-256 msgs exact, chronologically normalized from non-monotonic input)` |
| 6 | 0 | `149.09 MiB` | 1.03x | 165.9 | 371.5 | `149.09 MiB` | 1.03x | 174.4 | 296.0 | `PASS (SHA-256 msgs exact, chronologically normalized from non-monotonic input)` |
| 7 | 0 | `149.09 MiB` | 1.03x | 125.5 | 222.0 | `149.09 MiB` | 1.03x | 133.7 | 263.9 | `PASS (SHA-256 msgs exact, chronologically normalized from non-monotonic input)` |
| 8 | 0 | `149.09 MiB` | 1.03x | 162.4 | 301.6 | `149.09 MiB` | 1.03x | 166.8 | 254.3 | `PASS (SHA-256 msgs exact, chronologically normalized from non-monotonic input)` |
| 9 | 0 | `149.09 MiB` | 1.03x | 81.3 | 197.9 | `149.09 MiB` | 1.03x | 166.3 | 236.0 | `PASS (SHA-256 msgs exact, chronologically normalized from non-monotonic input)` |
| 10 | 0 | `149.09 MiB` | 1.03x | 148.5 | 262.7 | `149.09 MiB` | 1.03x | 163.7 | 232.2 | `PASS (SHA-256 msgs exact, chronologically normalized from non-monotonic input)` |

*Packed-size determinism across 10/10 runs:* lossless = **`True`** (`156,336,477 B`), quant (1mm) = **`True`** (`156,336,477 B`). *(Quant 1mm reports `PASS (no XYZ LiDAR; 100% lossless, chronologically normalized from non-monotonic input)`.)*

#### Throughput Summary (`MB/s` across 10 runs, Sprint 5.1)

| Metric | Min | Median | Max | Mean | Stddev |
| --- | ---: | ---: | ---: | ---: | ---: |
| Lossless Pack | 81.3 | **144.9** | 165.9 | 138.5 | 28.1 |
| Lossless Unpack | 197.9 | **266.8** | 371.5 | 274.7 | 48.4 |
| Quant (1mm) Pack | 130.5 | **162.9** | 174.4 | 155.7 | 15.6 |
| Quant (1mm) Unpack | 232.2 | **280.0** | 349.3 | 279.6 | 39.8 |

#### Per-Topic Breakdown (`pb fleet info`)

```text
FLEET INFO: /tmp/pb_info_tmp.pbf | v3 | size=156336477 B | windows=6 (5s) | msgs=13924 | auth=NONE | chain=NO | raw_exact=NO | time=0.140 ms
  TOPIC /camera/cam_wrist/color/image_rect_raw/compressed: msgs=814 | 64934167 -> 64935170 B (1.00x) | layout=RAW | cdr=CDR_MEDIA(s=0)
  TOPIC /camera/cam_top/color/image_raw/compressed: msgs=775 | 46752903 -> 46753627 B (1.00x) | layout=RAW | cdr=CDR_MEDIA(s=0)
  TOPIC /camera/cam_belly/color/image_raw/compressed: msgs=763 | 42521510 -> 42522173 B (1.00x) | layout=RAW | cdr=CDR_MEDIA(s=0)
  TOPIC /joint_states: msgs=5250 | 4221000 -> 1787659 B (2.36x) | layout=CDR_PHYS | cdr=AUTO_STRIDE(s=40)
  TOPIC /leader/joint_states: msgs=5267 | 1622236 -> 126925 B (12.78x) | layout=MULTI_COL
  TOPIC /tf: msgs=1055 | 941084 -> 131507 B (7.16x) | layout=RAW | cdr=AUTO_STRIDE(s=32)
```

#### Kernel `ru_maxrss` (`pb fleet pack --window 5s --level balanced`)

| `--max-ram` | Exit | `ru_maxrss` (KiB) | `ru_maxrss` (MiB) | `.pbf` Bytes |
| --- | ---: | ---: | ---: | ---: |
| `64M` | 0 | `136,192` | `133.00` | `156,336,477` |
| `32M` | 0 | `43,828` | `42.80` | `155,810,889` |
| `16M` | 0 | `25,488` | `24.89` | `155,850,407` |

#### Competitor Comparison (Single-Shot Baseline on Same Bag)

| Tool | Packed Bytes | Ratio (vs input file) | Encode MB/s | Decode MB/s | Verified |
| --- | ---: | ---: | ---: | ---: | --- |
| **`pb` lossless (10-run median, Sprint 5.1)** | `156,336,477` | **1.03x** | 144.9 | 266.8 | `PASS (chrono-normalized)` |
| `zstd-1` | `155,195,001` | 1.04x | 615.8 | 1343.9 | SHA-256 `True` |
| `zstd-3` | `153,995,817` | 1.05x | 313.4 | 1568.9 | SHA-256 `True` |
| `zstd-9` | `153,832,076` | 1.05x | 132.4 | 1075.6 | SHA-256 `True` |
| `lz4-1` | `157,138,565` | 1.03x | 697.2 | 573.4 | SHA-256 `True` |
| `lz4-9` | `156,008,362` | 1.04x | 130.6 | 639.7 | SHA-256 `True` |
| `cloudini-1.6.0` | N/A | - | - | - | `No PointCloud2 topic in bag` |

## 4. ARM64 Functional Verification (`qemu-aarch64` User-Mode Emulation)

> **Disclaimer:** The numbers below were executed under **`qemu-aarch64` user-mode emulation on an `x86_64` host** solely to verify functional correctness, binary execution, SBOM accuracy, and exact byte-level codec parity of `pb_1.0.0_arm64.deb`. **They do NOT represent native ARM64 / NVIDIA Jetson Orin throughput.**

| Check | Result |
| --- | --- |
| Package | `pb_1.0.0_arm64.deb` (`1,889,096 B`, `SHA-256: a924924e15ff54a1b6baec84d750ddc59932e567902fe7c0e77c06eee3cfd0ff`) |
| `pb audit sbom` | `target=aarch64-linux`, `external_crates=4`, `SHA-256: b99e3b08e1db1c60c104edf24c2e5c6362bee7661742c1b1d68614382c12a21f` |
| `realistic_50mb.mcap` lossless | **`20.96 MiB` (`2.39x`)**, `34.1 MB/s` pack / `78.4 MB/s` unpack (emulated) — **PASS** |
| `realistic_50mb.mcap` quant (1mm) | **`9.31 MiB` (`5.37x`)**, `55.7 MB/s` pack / `67.7 MB/s` unpack (emulated) — **PASS** |

## 5. Key Takeaways & Honest Caveats

- **LiDAR `PointCloud2` (`realistic_50mb.mcap`):** `pb` lossless achieves **`2.39x`** (`20.96 MiB` / `21,979,748 B`) vs `zstd-9`'s `1.50x` (`35.06 MiB`). `pb` 1mm achieves **`5.37x`** (`9.31 MiB` / `9,766,801 B`), which is **9.96% smaller** than `cloudini-1.6.0` (`10,846,857 B`, `4.84x`) with **1.74x faster median decode** (`410.7` vs `235.6 MB/s`) and **100% bit-exact non-XYZ fields**. Both packed sizes remained byte-identical in the Sprint 5.1 rebuild.
- **Already-compressed real bags (`pivot`, `robotis`):** When JPEG/PNG `CompressedImage` or Zstd MCAP chunks dominate the bag, no compressor can meaningfully shrink the image stream further (`1.02x–1.05x`). `pb`'s value on those bags is **zero-probing `CDR_MEDIA` passthrough**, strong compression on telemetry/state topics (`/joint_states` `2.36x`, `/leader/joint_states` `12.78x`, `/tf` `7.16x`, `/camera_*/calibration` `19–20x`), **low-RAM packing** (`24.89 MiB` kernel `ru_maxrss` at `--max-ram 16M` on a `154.23 MiB` bag), and crash-recoverable/authenticated `.pbf` framing.
- **Non-monotonic chunked bags resolved (Sprint 5.1):** `pb fleet bench` now handles non-monotonic input bags like `robotis_ev_button_push.mcap` (`2,016` input `log_time` inversions normalized to `0`) with exit code `0` on **10/10** runs using O(1)-RAM dual modular-sum + XOR multiset verification and schema/channel matching.
- **Still unbenchmarked:** Native ARM64 (Jetson Orin) throughput and real hardware depth-camera (`16UC1`/`32FC1`) bags.
