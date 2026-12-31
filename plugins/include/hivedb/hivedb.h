/* Copyright (c) 2026 QuanuX. SPDX-License-Identifier: AGPL-3.0-only */
#ifndef HIVEDB_HIVEDB_H
#define HIVEDB_HIVEDB_H

#include <stdint.h>

#if defined(_WIN32)
#if defined(HIVEDB_C_EXPORTS)
#define HIVEDB_C_API __declspec(dllexport)
#else
#define HIVEDB_C_API __declspec(dllimport)
#endif
#define HIVEDB_C_CALL __cdecl
#else
#define HIVEDB_C_API __attribute__((visibility("default")))
#define HIVEDB_C_CALL
#endif

#ifdef __cplusplus
#define HIVEDB_C_NOEXCEPT noexcept
extern "C" {
#else
#define HIVEDB_C_NOEXCEPT
#endif

#define HIVEDB_ABI_VERSION 1
#define HIVEDB_V1_MAX_BATCH_ROWS 32768

/* Only fixed-width integers cross the boundary. Enum constants name status codes. */
typedef int32_t hivedb_status_v1;
enum {
  HIVEDB_OK = 0,
  HIVEDB_INVALID_INPUT = 1,
  HIVEDB_UNSUPPORTED_FEATURE = 2,
  HIVEDB_CORRUPT = 3,
  HIVEDB_CAPACITY = 4,
  HIVEDB_STALE_HEAD = 5,
  HIVEDB_CONFLICT = 6,
  HIVEDB_BUSY = 7,
  HIVEDB_IO = 8,
  HIVEDB_OUTCOME_UNKNOWN = 9,
  HIVEDB_NOT_FOUND = 10,
  HIVEDB_INTERNAL_ERROR = 11
};

typedef struct hivedb_snapshot_v1 hivedb_snapshot_v1;

typedef struct hivedb_pin_v1 {
  uint64_t file_id;
  uint8_t root[32];
} hivedb_pin_v1;

typedef struct hivedb_row_v1 {
  uint64_t arrival_seq;
  int64_t ingress_ns, exchange_ns, value;
} hivedb_row_v1;

typedef struct hivedb_info_v1 {
  uint64_t stream, epoch, file_id, generation, row_count;
  uint8_t root[32], logical_digest[32];
  uint32_t format_version, reserved;
} hivedb_info_v1;

typedef struct hivedb_receipt_v1 {
  uint64_t request_id, generation, first_seq, last_seq;
  uint8_t root[32];
} hivedb_receipt_v1;

HIVEDB_C_API uint32_t HIVEDB_C_CALL hivedb_abi_version(void) HIVEDB_C_NOEXCEPT;
/* Static storage. Never free the returned string. */
HIVEDB_C_API const char *HIVEDB_C_CALL hivedb_v1_status_name(hivedb_status_v1 status)
    HIVEDB_C_NOEXCEPT;

/* Open an intact closed tick image. Optional pin comes from an independent source.
 * On failure *out is NULL. On success the snapshot owns all decoded data.
 * Path strings are NUL-terminated UTF-8. No input pointer is retained. */
HIVEDB_C_API hivedb_status_v1 HIVEDB_C_CALL hivedb_v1_open(
    const char *path, const hivedb_pin_v1 *pin, hivedb_snapshot_v1 **out) HIVEDB_C_NOEXCEPT;
HIVEDB_C_API hivedb_status_v1 HIVEDB_C_CALL
hivedb_v1_decode(const uint8_t *image, uint64_t bytes, const hivedb_pin_v1 *pin,
                 hivedb_snapshot_v1 **out) HIVEDB_C_NOEXCEPT;
HIVEDB_C_API void HIVEDB_C_CALL hivedb_v1_close(hivedb_snapshot_v1 *snapshot) HIVEDB_C_NOEXCEPT;

/* Outputs below are caller-owned and written only on success. */
HIVEDB_C_API hivedb_status_v1 HIVEDB_C_CALL hivedb_v1_info(const hivedb_snapshot_v1 *snapshot,
                                                           hivedb_info_v1 *out) HIVEDB_C_NOEXCEPT;
/* Read exactly count rows, starting at a one-based arrival sequence. */
HIVEDB_C_API hivedb_status_v1 HIVEDB_C_CALL hivedb_v1_read(const hivedb_snapshot_v1 *snapshot,
                                                           uint64_t first_seq, uint64_t count,
                                                           hivedb_row_v1 *out) HIVEDB_C_NOEXCEPT;
/* Both bounds are inclusive. An exchange-time tie favors the latest visible arrival. */
HIVEDB_C_API hivedb_status_v1 HIVEDB_C_CALL hivedb_v1_as_of(const hivedb_snapshot_v1 *snapshot,
                                                            int64_t exchange_ns,
                                                            uint64_t known_through,
                                                            hivedb_row_v1 *out) HIVEDB_C_NOEXCEPT;
/* Historical request in this snapshot only. Use resolve for an uncertain write. */
HIVEDB_C_API hivedb_status_v1 HIVEDB_C_CALL
hivedb_v1_receipt(const hivedb_snapshot_v1 *snapshot, uint64_t request_id,
                  hivedb_receipt_v1 *out) HIVEDB_C_NOEXCEPT;

/* Reader-only builds keep these symbols and return HIVEDB_UNSUPPORTED_FEATURE.
 * Create never replaces an existing file. Append one D02 batch with an expected
 * file ID and parent root (32 zero bytes for genesis). Retry with identical
 * parent, request ID and rows. Resolve holds the native exclusive writer lock. */
HIVEDB_C_API hivedb_status_v1 HIVEDB_C_CALL hivedb_v1_create(const char *path, uint64_t stream,
                                                             uint64_t epoch,
                                                             uint64_t file_id) HIVEDB_C_NOEXCEPT;
HIVEDB_C_API hivedb_status_v1 HIVEDB_C_CALL hivedb_v1_append(
    const char *path, const hivedb_pin_v1 *parent, uint64_t request_id, const hivedb_row_v1 *rows,
    uint64_t count, hivedb_receipt_v1 *out) HIVEDB_C_NOEXCEPT;
HIVEDB_C_API hivedb_status_v1 HIVEDB_C_CALL
hivedb_v1_resolve(const char *path, uint64_t file_id, uint64_t request_id,
                  hivedb_receipt_v1 *out) HIVEDB_C_NOEXCEPT;

#ifdef __cplusplus
}
#endif
#undef HIVEDB_C_NOEXCEPT
#undef HIVEDB_C_API
#undef HIVEDB_C_CALL
#endif
