#ifndef PB_FLEET_H
#define PB_FLEET_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Expected value returned by pb_fleet_abi_version(). */
#define PB_FLEET_ABI_VERSION 1u

/** Status codes returned by all pb_pbf_* functions (matches pb_core lib.rs). */
#define PB_STATUS_OK        0
#define PB_STATUS_INTEGRITY (-1)
#define PB_STATUS_MEMORY    (-2)
#define PB_STATUS_INVALID   (-3)
#define PB_STATUS_AUTH      (-4)
#define PB_STATUS_IO        (-5)

typedef struct PbPbfReaderHandle PbPbfReaderHandle;
typedef struct PbPbfWriterHandle PbPbfWriterHandle;

/** Returns the PB-FLEET C-ABI version (1). Separate from pb_abi_version() (4). */
uint32_t pb_fleet_abi_version(void);

/** Frees any byte buffer returned by pb_pbf_info_json / pb_pbf_read_window_msgs. */
void pb_free_buf(uint8_t *ptr, size_t cap);

/**
 * Opens a .pbf archive trailer/index (O(1), zero window decompression).
 * auth_key_ptr/auth_key_len may be arbitrary length (pass NULL/0 if unkeyed).
 * max_ram_bytes = 0 selects the default 64 MiB budget.
 */
int32_t pb_pbf_open(
    const uint8_t *path_ptr,
    size_t path_len,
    const uint8_t *auth_key_ptr,
    size_t auth_key_len,
    uint32_t require_auth,
    uint64_t max_ram_bytes,
    PbPbfReaderHandle **out_handle,
    uint8_t *err_buf,
    size_t err_cap
);

/** Closes and frees a reader handle (NULL-safe). */
void pb_pbf_close(PbPbfReaderHandle *handle);

/**
 * Returns UTF-8 JSON index metadata (version, window_ns, total_messages,
 * start_ns, end_ns, authenticated, raw_exact, precision_um, window_count,
 * schemas[], channels[], topics[], windows[]).
 * Caller must release *out_ptr with pb_free_buf(*out_ptr, *out_cap).
 */
int32_t pb_pbf_info_json(
    const PbPbfReaderHandle *handle,
    uint8_t **out_ptr,
    size_t *out_len,
    size_t *out_cap,
    uint8_t *err_buf,
    size_t err_cap
);

/** Returns the number of PBW3 windows in the opened archive (0 if handle is NULL). */
uint64_t pb_pbf_window_count(const PbPbfReaderHandle *handle);

/**
 * Decodes one PBW3 window into a compact flat little-endian buffer:
 *   u32 msg_count
 *   repeated msg_count times:
 *     u16 channel_id
 *     u32 sequence
 *     u64 log_time
 *     u64 publish_time
 *     u32 data_len
 *     u8  data[data_len]
 *
 * topic_filter_ptr/len is an optional comma-separated topic list (NULL/0 = all).
 * Caller must release *out_ptr with pb_free_buf(*out_ptr, *out_cap).
 */
int32_t pb_pbf_read_window_msgs(
    const PbPbfReaderHandle *handle,
    uint64_t window_idx,
    const uint8_t *topic_filter_ptr,
    size_t topic_filter_len,
    uint8_t **out_ptr,
    size_t *out_len,
    size_t *out_cap,
    uint8_t *err_buf,
    size_t err_cap
);

/**
 * Extracts a time/topic slice directly to an indexed standard MCAP v0 file.
 * Passing NULL/0 for topics_csv exports all channels in the archive.
 */
int32_t pb_pbf_slice_to_mcap(
    const PbPbfReaderHandle *handle,
    const uint8_t *topics_csv_ptr,
    size_t topics_csv_len,
    uint64_t start_ns,
    uint64_t end_ns,
    const uint8_t *out_path_ptr,
    size_t out_path_len,
    uint8_t *err_buf,
    size_t err_cap
);

/** Packs an MCAP v0 file to .pbf (precision_um = 0 means lossless, >= 10 quantized). */
int32_t pb_pbf_pack_mcap(
    const uint8_t *in_path,
    size_t in_len,
    const uint8_t *out_path,
    size_t out_len,
    uint64_t window_sec,
    uint32_t precision_um,
    uint32_t fast_mode,
    uint64_t max_ram_bytes,
    const uint8_t *auth_key_ptr,
    size_t auth_key_len,
    uint8_t *err_buf,
    size_t err_cap
);

/** Unpacks a .pbf archive back to a standard MCAP v0 file. */
int32_t pb_pbf_unpack_to_mcap(
    const uint8_t *in_path,
    size_t in_len,
    const uint8_t *out_path,
    size_t out_len,
    uint64_t max_ram_bytes,
    const uint8_t *auth_key_ptr,
    size_t auth_key_len,
    uint32_t require_auth,
    uint8_t *err_buf,
    size_t err_cap
);

/**
 * Creates a live streaming PBF3 writer writing directly to out_path (no temp rename),
 * so an abrupt SIGKILL leaves all flushed PBW3 windows salvageable by pb fleet recover.
 * auth_key_ptr/auth_key_len may be arbitrary length (NULL/0 = unauthenticated).
 * precision_um = 0 means lossless; >= 10 enables precision-bounded quantization.
 */
int32_t pb_pbf_writer_create(
    const uint8_t *out_path,
    size_t out_len,
    uint64_t window_sec,
    uint32_t precision_um,
    uint32_t fast_mode,
    uint64_t max_ram_bytes,
    const uint8_t *auth_key_ptr,
    size_t auth_key_len,
    uint32_t fsync_each_window,
    PbPbfWriterHandle **out_handle,
    uint8_t *err_buf,
    size_t err_cap
);

/** Registers or updates a schema definition (emitted in the next PBM3 metadata block). */
int32_t pb_pbf_writer_add_schema(
    PbPbfWriterHandle *handle,
    uint16_t id,
    const uint8_t *name_ptr,
    size_t name_len,
    const uint8_t *enc_ptr,
    size_t enc_len,
    const uint8_t *data_ptr,
    size_t data_len,
    uint8_t *err_buf,
    size_t err_cap
);

/** Registers or updates a channel definition (schema_id = 0 if schemaless). */
int32_t pb_pbf_writer_add_channel(
    PbPbfWriterHandle *handle,
    uint16_t id,
    uint16_t schema_id,
    const uint8_t *topic_ptr,
    size_t topic_len,
    const uint8_t *enc_ptr,
    size_t enc_len,
    uint8_t *err_buf,
    size_t err_cap
);

/** Appends a single live message into the writer's window buffer. */
int32_t pb_pbf_writer_write_msg(
    PbPbfWriterHandle *handle,
    uint16_t channel_id,
    uint32_t sequence,
    uint64_t log_time,
    uint64_t publish_time,
    const uint8_t *data_ptr,
    size_t data_len,
    uint8_t *err_buf,
    size_t err_cap
);

/** Flushes all open windows (and sync_all if fsync_each_window != 0). */
int32_t pb_pbf_writer_flush(
    PbPbfWriterHandle *handle,
    uint8_t *err_buf,
    size_t err_cap
);

/** Finalizes trailer/HMAC/header, fsyncs file + parent dir, and frees handle. */
int32_t pb_pbf_writer_finish(
    PbPbfWriterHandle *handle,
    uint8_t *err_buf,
    size_t err_cap
);

/** Aborts writing, removes out_path, and frees handle (NULL-safe). */
void pb_pbf_writer_abort(PbPbfWriterHandle *handle);

#ifdef __cplusplus
}
#endif

#endif /* PB_FLEET_H */
