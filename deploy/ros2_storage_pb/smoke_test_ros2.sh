#!/usr/bin/env bash
# Self-contained live smoke test for rosbag2_storage_pb (`ros2 bag record -s pb`).
# Publishes synthetic sensor_msgs/msg/PointCloud2 + std_msgs/msg/String via rclpy,
# records live to .pbf, stops cleanly with SIGINT, verifies PBF3 + pb-unpack verify,
# and unpacks to standard MCAP v0 checking exact recorded message counts.
#
# Usage:
#   ./smoke_test_ros2.sh [ws_install_dir] [pb_unpack_bin]
set -euo pipefail

WS_INSTALL="${1:-./install}"
PB_UNPACK_BIN="${2:-}"
OUT_DIR="/tmp/pb_ros2_smoke"
MCAP_OUT="/tmp/pb_ros2_smoke_unpacked.mcap"
N_PC2=10
N_STR=10

if [ -z "$PB_UNPACK_BIN" ]; then
  if command -v pb-unpack >/dev/null 2>&1; then
    PB_UNPACK_BIN="$(command -v pb-unpack)"
  elif [ -x "./public_release/pb-unpack" ]; then
    PB_UNPACK_BIN="./public_release/pb-unpack"
  elif [ -x "${WS_INSTALL}/bin/pb-unpack" ]; then
    PB_UNPACK_BIN="${WS_INSTALL}/bin/pb-unpack"
  else
    echo "ERROR: pb-unpack binary not found. Pass it as arg 2 or add to PATH." >&2
    exit 1
  fi
fi

# ROS 2 setup scripts may reference unset variables; temporarily disable -u.
set +u
if [ -n "${ROS_DISTRO:-}" ] && [ -f "/opt/ros/${ROS_DISTRO}/setup.bash" ]; then
  # shellcheck disable=SC1090
  source "/opt/ros/${ROS_DISTRO}/setup.bash"
fi
if [ -f "${WS_INSTALL}/setup.bash" ]; then
  # shellcheck disable=SC1090
  source "${WS_INSTALL}/setup.bash"
else
  echo "ERROR: Workspace setup.bash not found at ${WS_INSTALL}/setup.bash" >&2
  exit 1
fi
set -u

echo "=== 1. Check ros2 bag record lists 'pb' storage plugin ==="
HELP_OUT="$(ros2 bag record --help 2>&1)"
echo "$HELP_OUT" | grep -E 'storage|pb' || true
if ! echo "$HELP_OUT" | grep -qw "pb"; then
  echo "ERROR: 'pb' storage plugin not listed by 'ros2 bag record --help'" >&2
  exit 2
fi
echo "PASS: 'pb' storage plugin discovered by pluginlib."

echo "=== 2. Clean temp output paths ==="
rm -rf "$OUT_DIR" "$MCAP_OUT"

echo "=== 3. Start live recording: ros2 bag record -s pb ==="
if echo "$HELP_OUT" | grep -q -- "--topics"; then
  ros2 bag record -s pb -o "$OUT_DIR" --topics /pb_smoke/points /pb_smoke/chatter &
else
  ros2 bag record -s pb -o "$OUT_DIR" /pb_smoke/points /pb_smoke/chatter &
fi
REC_PID=$!

stop_recorder() {
  if ! kill -0 "$REC_PID" 2>/dev/null; then
    wait "$REC_PID" 2>/dev/null || true
    return 0
  fi
  kill -INT "$REC_PID" 2>/dev/null || true
  for _ in $(seq 1 50); do
    if ! kill -0 "$REC_PID" 2>/dev/null; then
      wait "$REC_PID" 2>/dev/null || true
      return 0
    fi
    sleep 0.1
  done
  echo "Recorder still running after SIGINT; sending SIGTERM..."
  kill -TERM "$REC_PID" 2>/dev/null || true
  for _ in $(seq 1 100); do
    if ! kill -0 "$REC_PID" 2>/dev/null; then
      wait "$REC_PID" 2>/dev/null || true
      return 0
    fi
    sleep 0.1
  done
  echo "ERROR: Recorder (PID $REC_PID) did not exit after SIGINT + SIGTERM; killing." >&2
  kill -KILL "$REC_PID" 2>/dev/null || true
  wait "$REC_PID" 2>/dev/null || true
  return 1
}

cleanup() {
  stop_recorder || true
}
trap cleanup EXIT

echo "=== 4. Publish ${N_PC2} PointCloud2 + ${N_STR} String messages via rclpy ==="
python3 - "$N_PC2" "$N_STR" <<'PY'
import struct
import sys
import time
import rclpy
from rclpy.node import Node
from sensor_msgs.msg import PointCloud2, PointField
from std_msgs.msg import String

n_pc2 = int(sys.argv[1])
n_str = int(sys.argv[2])

class SmokePublisher(Node):
    def __init__(self):
        super().__init__('pb_smoke_publisher')
        self.pc_pub = self.create_publisher(PointCloud2, '/pb_smoke/points', 20)
        self.str_pub = self.create_publisher(String, '/pb_smoke/chatter', 20)

def wait_for_subs(node, pub_a, pub_b, timeout_sec=15.0):
    deadline = time.monotonic() + timeout_sec
    while time.monotonic() < deadline:
        if pub_a.get_subscription_count() > 0 and pub_b.get_subscription_count() > 0:
            return True
        rclpy.spin_once(node, timeout_sec=0.05)
        time.sleep(0.05)
    return False

def make_pc2(node, frame_idx):
    n_pts = 128
    msg = PointCloud2()
    msg.header.stamp = node.get_clock().now().to_msg()
    msg.header.frame_id = 'lidar_link'
    msg.height = 1
    msg.width = n_pts
    msg.fields = [
        PointField(name='x', offset=0, datatype=PointField.FLOAT32, count=1),
        PointField(name='y', offset=4, datatype=PointField.FLOAT32, count=1),
        PointField(name='z', offset=8, datatype=PointField.FLOAT32, count=1),
        PointField(name='intensity', offset=12, datatype=PointField.FLOAT32, count=1),
    ]
    msg.is_bigendian = False
    msg.point_step = 16
    msg.row_step = n_pts * 16
    msg.is_dense = True
    buf = bytearray(n_pts * 16)
    for i in range(n_pts):
        x = 1.0 + 0.05 * i + 0.01 * frame_idx
        y = -2.0 + 0.03 * i
        z = 0.5 + 0.002 * frame_idx
        intensity = float((i * 2 + frame_idx) & 0xFF)
        struct.pack_into('<ffff', buf, i * 16, x, y, z, intensity)
    msg.data = bytes(buf)
    return msg

rclpy.init()
node = SmokePublisher()
try:
    if not wait_for_subs(node, node.pc_pub, node.str_pub):
        raise RuntimeError("Timed out waiting for ros2 bag recorder subscriptions")
    # Brief settle so DDS discovery completes before first message.
    time.sleep(0.5)
    count = max(n_pc2, n_str)
    for i in range(count):
        if i < n_pc2:
            node.pc_pub.publish(make_pc2(node, i))
        if i < n_str:
            s = String()
            s.data = f"pb-smoke-msg-{i}"
            node.str_pub.publish(s)
        rclpy.spin_once(node, timeout_sec=0.01)
        time.sleep(0.05)
    # Flush window tail before SIGINT.
    time.sleep(0.5)
finally:
    node.destroy_node()
    rclpy.shutdown()
PY

echo "=== 5. Stop recorder cleanly (SIGINT -> SIGTERM fallback) ==="
stop_recorder
trap - EXIT

echo "=== 6. Locate and verify .pbf output ==="
PBF_FILE="$(find "$OUT_DIR" -maxdepth 2 -type f -name '*.pbf' | sort | head -n 1)"
if [ -z "$PBF_FILE" ] || [ ! -s "$PBF_FILE" ]; then
  echo "ERROR: No non-empty .pbf file found in $OUT_DIR" >&2
  ls -laR "$OUT_DIR" || true
  exit 3
fi
echo "Recorded PBF: $PBF_FILE ($(stat -c '%s' "$PBF_FILE") bytes)"

MAGIC="$(head -c 4 "$PBF_FILE")"
if [ "$MAGIC" != "PBF3" ]; then
  echo "ERROR: Invalid magic header '$MAGIC' (expected 'PBF3')" >&2
  exit 4
fi
echo "PASS: Exact PBF3 magic header verified."

"$PB_UNPACK_BIN" verify "$PBF_FILE"
echo "PASS: pb-unpack verify passed."

echo "=== 7. Unpack .pbf -> standard MCAP v0 and verify exact message counts ==="
"$PB_UNPACK_BIN" unpack "$PBF_FILE" "$MCAP_OUT"
if [ ! -s "$MCAP_OUT" ]; then
  echo "ERROR: Unpacked MCAP file missing or empty: $MCAP_OUT" >&2
  exit 5
fi
echo "Unpacked MCAP: $MCAP_OUT ($(stat -c '%s' "$MCAP_OUT") bytes)"

python3 - "$MCAP_OUT" "$N_PC2" "$N_STR" <<'PY'
import struct
import sys

mcap_path = sys.argv[1]
exp_pc2 = int(sys.argv[2])
exp_str = int(sys.argv[3])

data = open(mcap_path, 'rb').read()
if not data.startswith(b'\x89MCAP0\r\n'):
    raise RuntimeError(f"Bad MCAP magic: {data[:8]!r}")

schemas = {}
channels = {}
counts = {}

def scan_records(buf):
    pos = 0
    end = len(buf)
    while pos + 9 <= end:
        op = buf[pos]
        rlen = struct.unpack_from('<Q', buf, pos + 1)[0]
        pos += 9
        if pos + rlen > end:
            break
        body = buf[pos:pos + rlen]
        pos += rlen
        if op == 0x03:  # Schema
            sid = struct.unpack_from('<H', body, 0)[0]
            nlen = struct.unpack_from('<I', body, 2)[0]
            name = body[6:6 + nlen].decode('utf-8', 'replace')
            schemas[sid] = name
        elif op == 0x04:  # Channel
            cid, sid = struct.unpack_from('<HH', body, 0)
            tlen = struct.unpack_from('<I', body, 4)[0]
            topic = body[8:8 + tlen].decode('utf-8', 'replace')
            channels[cid] = (topic, sid)
        elif op == 0x05:  # Message
            cid = struct.unpack_from('<H', body, 0)[0]
            counts[cid] = counts.get(cid, 0) + 1
        elif op == 0x06:  # Chunk
            # MCAP Chunk body: u64 start(0), u64 end(8), u64 uncomp_size(16), u32 uncomp_crc(24),
            #                  u32 comp_len(28), comp_bytes(32..), u64 rec_len, rec_bytes
            if len(body) >= 40:
                comp_len = struct.unpack_from('<I', body, 28)[0]
                comp_end = 32 + comp_len
                comp = body[32:comp_end].decode('utf-8', 'replace')
                r_off = comp_end + 8
                if comp == '' and r_off <= len(body):
                    rec_len = struct.unpack_from('<Q', body, comp_end)[0]
                    scan_records(body[r_off:r_off + rec_len])
                elif comp != '':
                    raise RuntimeError(f"Unexpected compressed MCAP chunk: {comp!r}")
        elif op == 0x02:  # Footer
            break

scan_records(data[8:])

topic_counts = {}
for cid, (topic, sid) in channels.items():
    sname = schemas.get(sid, '')
    c = counts.get(cid, 0)
    topic_counts[(topic, sname)] = c
    print(f"  channel id={cid} topic={topic} schema={sname} messages={c}")

got_pc2 = topic_counts.get(('/pb_smoke/points', 'sensor_msgs/msg/PointCloud2'), 0)
got_str = topic_counts.get(('/pb_smoke/chatter', 'std_msgs/msg/String'), 0)
if got_pc2 != exp_pc2 or got_str != exp_str:
    raise RuntimeError(
        f"Message count mismatch: got pc2={got_pc2} (expected {exp_pc2}), str={got_str} (expected {exp_str})"
    )
print(f"PASS: Standard MCAP verified ({got_pc2} PointCloud2 + {got_str} String = {got_pc2 + got_str} msgs).")
PY

echo "=== SMOKE TEST PASSED ==="
