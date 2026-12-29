#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Project Binary Contributors
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.

"""Standalone zero-dependency PBF3/PBF2 container & integrity verifier.

HONEST SCOPE:
  This script independently parses the PBF3/PBF2 binary container using only
  the Python standard library (zero dependency on `pb` or `pb_core.dll`). It
  inspects header flags, schemas, channels, topics, window offsets, and per-
  lane layout tags, and verifies:
    - 16-byte header & 20-byte big-endian EOF locator invariants
    - Trailer `meta_sha8` (SHA-256(hdr || tbody)[0..8])
    - Optional trailer `HMAC-SHA256(key, hdr || tbody)`
    - Every `PBM3` metadata block CRC32
    - Every `PBW3` window block CRC32 and `WindowEntry.sha8`

  It does NOT decompress or decode `PBW3` sensor payloads (PointCloud2,
  LivoxCustomMsg, DepthImage, etc.). For full payload decoding, use `pb` or
  the `pb_fleet.h` C-ABI decoder.
"""

from __future__ import annotations

import argparse
import hashlib
import hmac
import json
import os
import struct
import sys
import zlib
from pathlib import Path
from typing import Any, BinaryIO, Dict, List, Optional, Tuple

PBF_HDR_SIZE = 16
PBF_LOC_SIZE = 20
PBW3_HDR_SIZE = 36

PBF_FLAG_AUTH = 0x01
PBF_FLAG_RAW_EXACT = 0x02
PBF_FLAG_PREV_CHAIN = 0x04
PBF_FLAG_QUANT = 0x08

LAYOUT_NAMES = {
    0: "RAW",
    1: "RECORD_TRANSPOSE",
    2: "TRANSPOSE+SUB",
    3: "TRANSPOSE+XOR",
    4: "NL_JOIN",
    5: "STRIDE16",
    6: "STRIDE16+SUB",
    7: "STRIDE32",
    8: "STRIDE32+SUB",
    9: "CDR_COL",
    10: "AUTO_COL+NUM",
    11: "MULTI_COL",
    12: "CDR_PHYS",
    13: "CDR_QUANT",
}

CDR_KIND_NAMES = {
    0: "NONE",
    1: "CDR_PC2",
    2: "CDR_LIVOX",
    3: "CDR_IMU",
    4: "CDR_ODOM",
    5: "CDR_SCAN",
    6: "CDR_AUTO",
    7: "CDR_DEPTH",
    8: "CDR_MEDIA",
}


class PbfFormatError(Exception):
    pass


class Cursor:
    def __init__(self, buf: bytes, pos: int = 0) -> None:
        self.buf = buf
        self.pos = pos

    def remaining(self) -> int:
        return len(self.buf) - self.pos

    def read_bytes(self, n: int) -> bytes:
        if n < 0 or self.pos + n > len(self.buf):
            raise PbfFormatError(f"Truncated buffer: need {n} bytes at offset {self.pos}")
        out = self.buf[self.pos : self.pos + n]
        self.pos += n
        return out

    def u8(self) -> int:
        return self.read_bytes(1)[0]

    def u16_le(self) -> int:
        return struct.unpack("<H", self.read_bytes(2))[0]

    def u32_le(self) -> int:
        return struct.unpack("<I", self.read_bytes(4))[0]

    def u64_le(self) -> int:
        return struct.unpack("<Q", self.read_bytes(8))[0]

    def read_str(self) -> str:
        n = self.u32_le()
        return self.read_bytes(n).decode("utf-8", errors="replace")

    def read_map(self) -> List[Tuple[str, str]]:
        mlen = self.u32_le()
        end = self.pos + mlen
        if end > len(self.buf):
            raise PbfFormatError("Truncated map field")
        items: List[Tuple[str, str]] = []
        while self.pos < end:
            k = self.read_str()
            v = self.read_str()
            items.append((k, v))
        if self.pos != end:
            raise PbfFormatError("Map length mismatch")
        return items

    def uvarint(self, max_val: int = (1 << 64) - 1) -> int:
        val = 0
        shift = 0
        while True:
            b = self.u8()
            val |= (b & 0x7F) << shift
            if val > max_val:
                raise PbfFormatError("Varint exceeds maximum allowed value")
            if (b & 0x80) == 0:
                return val
            shift += 7
            if shift >= 70:
                raise PbfFormatError("Varint overflow")


def decode_schema_body(raw: bytes) -> Dict[str, Any]:
    c = Cursor(raw)
    sid = c.u16_le()
    name = c.read_str()
    encoding = c.read_str()
    dlen = c.u32_le()
    if c.pos + dlen != len(raw):
        raise PbfFormatError(f"Schema {sid} data length mismatch")
    return {"id": sid, "name": name, "encoding": encoding, "data_bytes": dlen}


def decode_channel_body(raw: bytes) -> Dict[str, Any]:
    c = Cursor(raw)
    cid = c.u16_le()
    sid = c.u16_le()
    topic = c.read_str()
    enc = c.read_str()
    meta = c.read_map()
    if c.pos != len(raw):
        raise PbfFormatError(f"Trailing bytes in channel {cid}")
    return {
        "id": cid,
        "schema_id": sid,
        "topic": topic,
        "message_encoding": enc,
        "metadata_entries": len(meta),
    }


def decode_metadata_body(raw: bytes) -> Dict[str, Any]:
    c = Cursor(raw)
    name = c.read_str()
    meta = c.read_map()
    if c.pos != len(raw):
        raise PbfFormatError("Trailing bytes in metadata record")
    return {"name": name, "entries": len(meta)}


def decode_attachment_body(raw: bytes) -> Dict[str, Any]:
    c = Cursor(raw)
    log_time = c.u64_le()
    create_time = c.u64_le()
    name = c.read_str()
    media_type = c.read_str()
    dlen = c.u64_le()
    if c.pos + dlen + 4 != len(raw):
        raise PbfFormatError(f"Attachment '{name}' length mismatch")
    body_end = c.pos + dlen
    stored_crc = struct.unpack("<I", raw[body_end : body_end + 4])[0]
    if stored_crc != 0:
        calc = zlib.crc32(raw[:body_end]) & 0xFFFFFFFF
        if calc != stored_crc:
            raise PbfFormatError(
                f"Attachment '{name}' CRC32 mismatch: calc={calc:#x} stored={stored_crc:#x}"
            )
    return {
        "name": name,
        "media_type": media_type,
        "log_time": log_time,
        "create_time": create_time,
        "data_bytes": dlen,
    }


def peek_topic_lane(blob: bytes) -> Dict[str, Any]:
    c = Cursor(blob)
    n = c.uvarint(100_000_000)
    if n == 0:
        return {"messages": 0, "layout": 0, "layout_name": "RAW", "comp_payload_bytes": 0}
    _t0 = c.u64_le()
    if n >= 2:
        _zd1 = c.uvarint()
        if n >= 3:
            dlen = c.uvarint(c.remaining())
            c.read_bytes(dlen)
    pflag = c.u8()
    if pflag == 0:
        pass
    elif pflag == 1:
        _ = c.uvarint()
    elif pflag == 2:
        pl = c.uvarint(c.remaining())
        c.read_bytes(pl)
    else:
        raise PbfFormatError(f"Invalid pub_diff flag {pflag}")
    sflag = c.u8()
    if sflag == 0:
        pass
    elif sflag == 1:
        _ = c.u32_le()
    elif sflag == 2:
        _ = c.u32_le()
        if n >= 2:
            sl = c.uvarint(c.remaining())
            c.read_bytes(sl)
    else:
        raise PbfFormatError(f"Invalid seq flag {sflag}")
    lflag = c.u8()
    if lflag == 0:
        _ = c.u32_le()
    elif lflag == 1:
        ll = c.uvarint(c.remaining())
        c.read_bytes(ll)
    else:
        raise PbfFormatError(f"Invalid lens flag {lflag}")
    layout = c.u8()
    plen = c.uvarint(c.remaining())
    info: Dict[str, Any] = {
        "messages": n,
        "layout": layout,
        "layout_name": LAYOUT_NAMES.get(layout, f"UNKNOWN({layout})"),
        "comp_payload_bytes": plen,
    }
    if layout == 13 and plen >= 4 and c.remaining() >= 4:
        info["quant_step_um"] = struct.unpack("<I", c.buf[c.pos : c.pos + 4])[0]
    return info


def inspect_pbf(path: Path, auth_key: Optional[bytes] = None) -> Dict[str, Any]:
    fsize = os.path.getsize(path)
    if fsize < PBF_HDR_SIZE + 8 + PBF_LOC_SIZE:
        raise PbfFormatError(f"File too small ({fsize} bytes)")

    with open(path, "rb") as f:
        hdr = f.read(PBF_HDR_SIZE)
        magic = hdr[0:4]
        ver = hdr[4]
        flags = hdr[5]
        if (magic, ver) not in ((b"PBF3", 3), (b"PBF2", 2)):
            raise PbfFormatError(f"Invalid magic/version: {magic!r} v{ver}")
        if hdr[6] != 0 or hdr[7] != 0:
            raise PbfFormatError("Reserved header bytes must be zero")
        window_ns = struct.unpack("<Q", hdr[8:16])[0]
        if window_ns == 0:
            raise PbfFormatError("Header window_ns is zero")

        is_auth = (flags & PBF_FLAG_AUTH) != 0
        is_raw_exact = (flags & PBF_FLAG_RAW_EXACT) != 0
        has_prev_chain = (flags & PBF_FLAG_PREV_CHAIN) != 0
        is_quant = (flags & PBF_FLAG_QUANT) != 0

        f.seek(fsize - PBF_LOC_SIZE)
        loc = f.read(PBF_LOC_SIZE)
        if loc[16:20] != magic:
            raise PbfFormatError(f"EOF locator magic mismatch: {loc[16:20]!r} != {magic!r}")
        t_off, t_len = struct.unpack(">QQ", loc[0:16])
        tag_len = 32 if is_auth else 0
        expected_size = t_off + t_len + 8 + tag_len + PBF_LOC_SIZE
        if t_off < PBF_HDR_SIZE or expected_size != fsize:
            raise PbfFormatError(
                f"Trailer locator invariant failed: t_off={t_off}, t_len={t_len}, "
                f"expected_size={expected_size}, actual_size={fsize}"
            )

        f.seek(t_off)
        tbody = f.read(t_len)
        meta_sha8_stored = f.read(8)
        hmac_stored = f.read(32) if is_auth else b""

        meta_sha8_calc = hashlib.sha256(hdr + tbody).digest()[:8]
        if not hmac.compare_digest(meta_sha8_calc, meta_sha8_stored):
            raise PbfFormatError(
                f"Trailer meta_sha8 mismatch: calc={meta_sha8_calc.hex()} stored={meta_sha8_stored.hex()}"
            )

        hmac_status = "UNSIGNED"
        if is_auth:
            if auth_key is not None:
                calc_hmac = hmac.new(auth_key, hdr + tbody, hashlib.sha256).digest()
                if not hmac.compare_digest(calc_hmac, hmac_stored):
                    raise PbfFormatError("HMAC-SHA256 authentication FAILED (wrong key or tampered trailer/header)")
                hmac_status = "VERIFIED"
            else:
                hmac_status = "PRESENT_NOT_CHECKED"
        elif auth_key is not None:
            raise PbfFormatError("Auth key provided, but file is unsigned (PBF_FLAG_AUTH not set)")

        # Parse trailer body
        tc = Cursor(tbody)
        profile = tc.read_str()
        library = tc.read_str()
        total_messages = tc.u64_le()
        start_ns = tc.u64_le()
        end_ns = tc.u64_le()
        prev_flag = tc.u8()
        prev_clip_sha256 = None
        if prev_flag == 1:
            prev_clip_sha256 = tc.read_bytes(32).hex()
        elif prev_flag != 0:
            raise PbfFormatError(f"Invalid prev_clip flag: {prev_flag}")
        raw_blob_off = tc.u64_le()
        raw_blob_len = tc.u64_le()

        schemas = [decode_schema_body(tc.read_bytes(tc.u32_le())) for _ in range(tc.u32_le())]
        channels = [decode_channel_body(tc.read_bytes(tc.u32_le())) for _ in range(tc.u32_le())]
        metadata = [decode_metadata_body(tc.read_bytes(tc.u32_le())) for _ in range(tc.u32_le())]
        attachments = [decode_attachment_body(tc.read_bytes(tc.u64_le())) for _ in range(tc.u32_le())]

        topics = []
        for _ in range(tc.u32_le()):
            tname = tc.read_str()
            msgs = tc.u64_le()
            raw_b = tc.u64_le()
            comp_b = tc.u64_le()
            w_ly = tc.u8()
            cdr_k = tc.u8()
            stride = tc.u32_le()
            topics.append(
                {
                    "topic": tname,
                    "messages": msgs,
                    "raw_payload_bytes": raw_b,
                    "comp_payload_bytes": comp_b,
                    "winning_layout": w_ly,
                    "winning_layout_name": LAYOUT_NAMES.get(w_ly, f"UNKNOWN({w_ly})"),
                    "cdr_kind": cdr_k,
                    "cdr_kind_name": CDR_KIND_NAMES.get(cdr_k, f"UNKNOWN({cdr_k})"),
                    "stride": stride,
                }
            )

        windows = []
        for _ in range(tc.u32_le()):
            wid = tc.u32_le()
            ws = tc.u64_le()
            we = tc.u64_le()
            tmask = tc.u64_le()
            foff = tc.u64_le()
            blen = tc.u32_le()
            sha8 = tc.read_bytes(8)
            if foff + blen > t_off:
                raise PbfFormatError(f"Window {wid} extends past trailer offset {t_off}")
            windows.append(
                {
                    "window_id": wid,
                    "start_ns": ws,
                    "end_ns": we,
                    "topic_mask": hex(tmask),
                    "payload_offset": foff,
                    "payload_bytes": blen,
                    "sha8": sha8.hex(),
                }
            )

        precision_um = tc.u32_le() if is_quant else None
        if tc.remaining() != 0:
            raise PbfFormatError(f"Trailing {tc.remaining()} unparsed bytes in trailer")

        # Verify every window's sha8 against trailer index
        indexed_windows = {w["payload_offset"]: w for w in windows}
        pbm3_count = 0
        pbw3_count = 0
        pbr3_count = 0
        pbm3_crc_ok = 0
        pbw3_crc_ok = 0
        window_sha8_ok = 0
        stream_pos = PBF_HDR_SIZE
        verified_win_details: List[Dict[str, Any]] = []

        while stream_pos < t_off:
            f.seek(stream_pos)
            tag = f.read(4)
            if len(tag) != 4:
                raise PbfFormatError(f"Truncated block tag at offset {stream_pos}")
            if tag == b"PBM3":
                mlen_b = f.read(4)
                mcrc_b = f.read(4)
                if len(mlen_b) != 4 or len(mcrc_b) != 4:
                    raise PbfFormatError(f"Truncated PBM3 header at {stream_pos}")
                mlen = struct.unpack("<I", mlen_b)[0]
                mcrc_stored = struct.unpack("<I", mcrc_b)[0]
                if stream_pos + 12 + mlen > t_off:
                    raise PbfFormatError(f"PBM3 at {stream_pos} extends past trailer")
                mbody = f.read(mlen)
                crc_calc = zlib.crc32(tag + mlen_b + mbody) & 0xFFFFFFFF
                if crc_calc != mcrc_stored:
                    raise PbfFormatError(
                        f"PBM3 CRC32 mismatch at {stream_pos}: calc={crc_calc:#x} stored={mcrc_stored:#x}"
                    )
                pbm3_count += 1
                pbm3_crc_ok += 1
                stream_pos += 12 + mlen
            elif tag == b"PBW3":
                rest_hdr = f.read(PBW3_HDR_SIZE - 4)
                if len(rest_hdr) != PBW3_HDR_SIZE - 4:
                    raise PbfFormatError(f"Truncated PBW3 header at {stream_pos}")
                whdr = tag + rest_hdr
                wid, ws, we, plen, wcrc_stored = struct.unpack("<IQQQI", whdr[4:36])
                payload_off = stream_pos + PBW3_HDR_SIZE
                if payload_off + plen > t_off:
                    raise PbfFormatError(f"PBW3 window {wid} at {stream_pos} extends past trailer")
                payload = f.read(plen)
                crc_calc = zlib.crc32(whdr[:32] + payload) & 0xFFFFFFFF
                if crc_calc != wcrc_stored:
                    raise PbfFormatError(
                        f"PBW3 window {wid} CRC32 mismatch at {stream_pos}: "
                        f"calc={crc_calc:#x} stored={wcrc_stored:#x}"
                    )
                pbw3_crc_ok += 1
                w_entry = indexed_windows.get(payload_off)
                if w_entry is None:
                    raise PbfFormatError(f"PBW3 window {wid} at payload_off={payload_off} missing from trailer index")
                if w_entry["window_id"] != wid or w_entry["payload_bytes"] != plen:
                    raise PbfFormatError(f"PBW3 window {wid} header disagrees with trailer index")
                sha8_calc = hashlib.sha256(payload).digest()[:8].hex()
                if not hmac.compare_digest(sha8_calc, w_entry["sha8"]):
                    raise PbfFormatError(
                        f"PBW3 window {wid} sha8 mismatch: calc={sha8_calc} stored={w_entry['sha8']}"
                    )
                window_sha8_ok += 1

                # Peek topic lane headers (no payload decompression)
                wc = Cursor(payload)
                ol = wc.uvarint(wc.remaining())
                wc.read_bytes(ol)
                ntop = wc.uvarint(65536)
                tab = [(wc.u16_le(), wc.u32_le(), wc.u32_le()) for _ in range(ntop)]
                lane_base = wc.pos
                lanes = []
                for cid, loff, llen in tab:
                    if lane_base + loff + llen > len(payload):
                        raise PbfFormatError(f"Window {wid} topic lane ch={cid} exceeds bounds")
                    lane_info = peek_topic_lane(payload[lane_base + loff : lane_base + loff + llen])
                    lane_info["channel_id"] = cid
                    lanes.append(lane_info)
                verified_win_details.append(
                    {
                        "window_id": wid,
                        "start_ns": ws,
                        "end_ns": we,
                        "payload_offset": payload_off,
                        "payload_bytes": plen,
                        "crc32": f"0x{wcrc_stored:08x}",
                        "sha8": sha8_calc,
                        "lanes": lanes,
                    }
                )
                pbw3_count += 1
                stream_pos = payload_off + plen
            elif tag == b"PBR3":
                rlen_b = f.read(8)
                if len(rlen_b) != 8:
                    raise PbfFormatError(f"Truncated PBR3 header at {stream_pos}")
                rlen = struct.unpack("<Q", rlen_b)[0]
                if stream_pos + 12 + rlen > t_off:
                    raise PbfFormatError(f"PBR3 at {stream_pos} extends past trailer")
                pbr3_count += 1
                stream_pos += 12 + rlen
            else:
                raise PbfFormatError(f"Unknown block magic {tag!r} at offset {stream_pos}")

        if pbw3_count != len(windows):
            raise PbfFormatError(
                f"Window count mismatch: stream={pbw3_count}, trailer={len(windows)}"
            )

    return {
        "status": "PASS",
        "scope": "Container framing, metadata, CRC32, SHA-256/8, and HMAC-SHA256 only (does NOT decode compressed PBW3 sensor payloads).",
        "file": str(path),
        "file_bytes": fsize,
        "format": f"{magic.decode('ascii')} v{ver}",
        "flags": {
            "raw": f"0x{flags:02x}",
            "auth": is_auth,
            "raw_exact": is_raw_exact,
            "prev_chain": has_prev_chain,
            "quant": is_quant,
        },
        "window_ns": window_ns,
        "profile": profile,
        "library": library,
        "total_messages": total_messages,
        "start_ns": start_ns,
        "end_ns": end_ns,
        "prev_clip_sha256": prev_clip_sha256,
        "raw_blob_off": raw_blob_off,
        "raw_blob_len": raw_blob_len,
        "precision_um": precision_um,
        "trailer": {"offset": t_off, "bytes": t_len, "meta_sha8": meta_sha8_calc.hex(), "hmac_status": hmac_status},
        "integrity": {
            "pbm3_blocks": pbm3_count,
            "pbm3_crc32_ok": pbm3_crc_ok,
            "pbw3_blocks": pbw3_count,
            "pbw3_crc32_ok": pbw3_crc_ok,
            "window_sha8_ok": window_sha8_ok,
            "pbr3_blocks": pbr3_count,
        },
        "schemas": schemas,
        "channels": channels,
        "metadata_count": len(metadata),
        "attachment_count": len(attachments),
        "topics": topics,
        "windows": verified_win_details,
    }


def _load_key(auth_key: Optional[str], auth_key_file: Optional[str]) -> Optional[bytes]:
    if auth_key and auth_key_file:
        raise PbfFormatError("Specify either --auth-key or --auth-key-file, not both")
    if auth_key is not None:
        return auth_key.encode("utf-8")
    if auth_key_file is not None:
        return Path(auth_key_file).read_bytes().strip()
    return None


def main(argv: Optional[List[str]] = None) -> int:
    ap = argparse.ArgumentParser(
        description="Standalone zero-dependency PBF3/PBF2 container & integrity verifier (does not decode payloads)."
    )
    ap.add_argument("pbf_file", help="Path to .pbf file")
    ap.add_argument("--auth-key", default=None, help="UTF-8 HMAC auth key")
    ap.add_argument("--auth-key-file", default=None, help="Path to HMAC auth key file")
    ap.add_argument("--json", action="store_true", help="Emit JSON output")
    args = ap.parse_args(argv)

    try:
        key = _load_key(args.auth_key, args.auth_key_file)
        rep = inspect_pbf(Path(args.pbf_file), auth_key=key)
    except Exception as exc:
        if args.json:
            print(json.dumps({"status": "FAIL", "error": str(exc)}, indent=2))
        else:
            print(f"PBF INSPECT FAIL: {exc}", file=sys.stderr)
        return 1

    if args.json:
        print(json.dumps(rep, indent=2))
    else:
        fl = rep["flags"]
        ig = rep["integrity"]
        print(f"PBF INSPECT PASS: {rep['file']} ({rep['file_bytes']} B)")
        print(f"  Format: {rep['format']} | flags={fl['raw']} (auth={fl['auth']}, raw_exact={fl['raw_exact']}, prev_chain={fl['prev_chain']}, quant={fl['quant']})")
        print(f"  Trailer: off={rep['trailer']['offset']} len={rep['trailer']['bytes']} meta_sha8={rep['trailer']['meta_sha8']} hmac={rep['trailer']['hmac_status']}")
        print(f"  Integrity: PBM3 CRC32 {ig['pbm3_crc32_ok']}/{ig['pbm3_blocks']} | PBW3 CRC32 {ig['pbw3_crc32_ok']}/{ig['pbw3_blocks']} | sha8 {ig['window_sha8_ok']}/{ig['pbw3_blocks']} | PBR3={ig['pbr3_blocks']}")
        print(f"  Messages: {rep['total_messages']} | window_ns={rep['window_ns']} | precision_um={rep['precision_um']}")
        print(f"  Schemas ({len(rep['schemas'])}): " + ", ".join(f"{s['id']}:{s['name']}" for s in rep["schemas"]))
        print(f"  Channels ({len(rep['channels'])}): " + ", ".join(f"{c['id']}:{c['topic']}" for c in rep["channels"]))
        for t in rep["topics"]:
            print(
                f"  TOPIC {t['topic']}: msgs={t['messages']} | {t['raw_payload_bytes']} -> {t['comp_payload_bytes']} B "
                f"| layout={t['winning_layout']}({t['winning_layout_name']}) | cdr={t['cdr_kind_name']}(s={t['stride']})"
            )
        print(f"  Note: {rep['scope']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
