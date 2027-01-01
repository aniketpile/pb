# `rosbag2_storage_pb` — Direct Live `.pbf` Storage Plugin for ROS 2

C++17 `pluginlib` storage plugin implementing `rosbag2_storage::storage_interfaces::ReadWriteInterface`
across **ROS 2 Humble (`0.15.x`), Jazzy (`0.26.x`), and Lyrical Luth (`0.33.x`) LTS**.

Links strictly against the public C header [`include/pb_fleet.h`](../../include/pb_fleet.h) and
precompiled `libpb_core.so` with an embedded `$ORIGIN` RPATH (`LD_LIBRARY_PATH` not required).
Writes crash-resilient `PBF3` / `PBW3` windows directly with zero intermediate `.mcap` files.

## Build (Linux / Jetson with ROS 2 sourced)

```bash
colcon build --packages-select rosbag2_storage_pb \
  --cmake-args \
    -DCMAKE_BUILD_TYPE=Release \
    -DPB_CORE_INCLUDE_DIR=/path/to/include \
    -DPB_CORE_LIB_DIR=/path/to/lib
source install/setup.bash
```

The install step automatically copies `libpb_core.so` alongside `libpb_storage_plugin.so` and sets
`INSTALL_RPATH "$ORIGIN"` so `ros2 bag` resolves `libpb_core.so` without environment overrides.

## Usage

```bash
# Optional HMAC authentication key (arbitrary length)
export PB_AUTH_KEY="your-fleet-secret"

# Record directly to crash-resilient PBF3 (default: lossless, fast, fsync per 5s window)
ros2 bag record -s pb -o live_capture /ouster/points /imu/data

# Record with 1mm precision-bounded LiDAR quantization preset
ros2 bag record -s pb --storage-preset-profile lidar_1mm -o live_capture_1mm /ouster/points

# Record with bounded 32 MiB edge RAM cap
ros2 bag record -s pb --storage-preset-profile edge_1mm -o live_edge /ouster/points

# Replay directly from .pbf without unpacking
ros2 bag play -s pb live_capture/live_capture_0.pbf
```

### Supported Presets (`--storage-preset-profile` or `PB_STORAGE_PRESET`)

| Preset | Precision | Level | Max RAM | Window | Fsync/Window |
| --- | --- | --- | --- | --- | --- |
| `default` / `lossless` | lossless (`0`) | `fast` | 64 MiB | 5 s | yes |
| `lossless_balanced` | lossless (`0`) | `balanced` | 64 MiB | 5 s | yes |
| `lidar_1mm` / `quant_1mm` | 1 mm (`1000 um`) | `fast` | 64 MiB | 5 s | yes |
| `lidar_1mm_balanced` | 1 mm (`1000 um`) | `balanced` | 64 MiB | 5 s | yes |
| `edge` / `edge_lossless` | lossless (`0`) | `fast` | 32 MiB | 5 s | yes |
| `edge_1mm` | 1 mm (`1000 um`) | `fast` | 32 MiB | 5 s | yes |

### Config File (`--storage-config-uri`)

Optional simple `key: value` (or `key=value`) config file overriding any preset field:

```yaml
preset: lidar_1mm
window_sec: 5
precision_um: 1000
level: fast
max_ram_mb: 64
fsync_each_window: true
```

## Live Smoke Test

```bash
./deploy/ros2_storage_pb/smoke_test_ros2.sh ./install /path/to/pb-unpack
```

Verifies `ros2 bag record --help` lists `pb`, publishes live `PointCloud2` + `String` messages
over `rclpy`, records with `-s pb`, stops cleanly on `SIGINT`, verifies `PBF3` + `pb-unpack verify`,
and unpacks to standard MCAP v0 checking exact message counts.
