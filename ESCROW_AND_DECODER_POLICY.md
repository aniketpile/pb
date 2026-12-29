# Escrow, Continuity & Independent Decoder Policy

Enterprise robotics fleets retain safety and incident recordings for **5–10+ years** (including EU Machinery Regulation `(EU) 2023/1230` Annex III obligations). Project Binary (`pb`) addresses vendor-continuity ("bus factor = 1") risk through three concrete mechanisms available to commercial pilots and production licensees.

## 1. Open Container Specification & Independent Verifier (Available Today)

- **Byte-level specification:** `docs/PBF3_SPEC.md` documents the complete `PBF3` framing, header flags, `PBM3`, `PBW3`, `PBR3`, Fast Trailer, `CRC32`, `meta_sha8`, and `HMAC-SHA256` layout.
- **Zero-dependency container verifier:** `open_reader/pbf_inspect.py` (MIT-licensed, Python 3 stdlib only) independently parses any `.pbf` file and verifies framing, metadata, CRCs, `sha8`, and `HMAC-SHA256` without `pb` or `pb_core.dll`.
- **Standard MCAP exit ramp:** Every incident bundle (`incident.mcap`) and sliced export produced by `pb` is standard, uncompressed or indexed **MCAP v0**, readable directly by Foxglove Studio, ROS 2 `rosbag2`, `mcap` CLI, Python `mcap`, and Rerun with zero `pb` dependency.

> **Honest scope note:** `open_reader/pbf_inspect.py` verifies container structure and cryptographic integrity only; it does **not** decompress `PBW3` sensor payloads. Full payload decoding requires `pb`, `pb_core.dll` / `libpb_core.so`, or the decoder source covered below.

## 2. Commercial Continuity Options (Enterprise Contract Addendum)

For paid pilots and fleet deployments, customers may select one or more of the following continuity protections:

1. **Third-Party Source Escrow**
   - Full Rust source code for the `PBF3` decoder, `pb_fleet` C-ABI library, and reproducible build scripts are deposited with an independent escrow agent (e.g., Iron Mountain, EscrowTech, or a customer-designated encrypted mirror).
   - Release triggers include vendor insolvency, discontinuation of maintenance, or uncured SLA failure.
2. **Perpetual Read-Only Decoder Binary License**
   - Even if a commercial subscription terminates, customers retain a perpetual, royalty-free, irrevocable license to run the deployed `pb` CLI and `pb_core` (`pb_fleet.h`) decoder binaries offline against all historical `.pbf` archives, with zero license-server phone-home.
3. **Enterprise-Triggered MIT Decoder Carve-Out**
   - For qualifying enterprise contracts, Project Binary commits to maintaining a clean, read-only reference decoder (covering `PBF3` framing + `PBW3` lane decoders) under the MIT license upon contract execution or defined sunset trigger, eliminating lock-in risk permanently.

## 3. Recommended Archival Best Practice

- Keep long-term regulatory **incident bundles** in standard `incident.mcap` + `custody.json` + `custody.sig.json` + Ed25519 public key (already readable by third-party tools forever).
- Use `.pbf` for high-density rolling edge storage, Hub transport, and fleet archives—with pinned `pb` binaries + `SHA256SUMS.txt` + `pb.sbom.json` archived alongside the fleet data.
