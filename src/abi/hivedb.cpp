// Copyright (c) 2026 QuanuX
// SPDX-License-Identifier: AGPL-3.0-only
#include <hivedb/closed_snapshot.hpp>
#include <hivedb/hivedb.h>
#include <hivedb/reader.hpp>
#ifndef HIVEDB_READER_ONLY
#include <hivedb/writer.hpp>
#endif

#include <algorithm>
#include <cstring>
#include <new>
#include <utility>

struct hivedb_snapshot_v1 {
  hivedb::Snapshot value;
};

namespace {
using Status = hivedb_status_v1;
using U = uint64_t;
static_assert(HIVEDB_V1_MAX_BATCH_ROWS == hivedb::max_batch_rows);
static_assert(sizeof(hivedb::Digest) == sizeof(hivedb_pin_v1::root));

Status translate(hivedb::Errc code) noexcept {
  using enum hivedb::Errc;
  switch (code) {
  case invalid_input:
    return HIVEDB_INVALID_INPUT;
  case unsupported_feature:
    return HIVEDB_UNSUPPORTED_FEATURE;
  case corrupt:
    return HIVEDB_CORRUPT;
  case capacity:
    return HIVEDB_CAPACITY;
  case stale_head:
    return HIVEDB_STALE_HEAD;
  case conflict:
    return HIVEDB_CONFLICT;
  case busy:
    return HIVEDB_BUSY;
  case io:
    return HIVEDB_IO;
  case outcome_unknown:
    return HIVEDB_OUTCOME_UNKNOWN;
  }
  return HIVEDB_INTERNAL_ERROR;
}

template <typename F> Status guard(F operation) noexcept {
  try {
    return operation();
  } catch (const hivedb::Error &error) {
    return translate(error.code());
  } catch (const std::bad_alloc &) {
    return HIVEDB_CAPACITY;
  } catch (const std::filesystem::filesystem_error &) {
    return HIVEDB_IO;
  } catch (...) {
    return HIVEDB_INTERNAL_ERROR;
  }
}

std::filesystem::path path_from(const char *path) {
#ifdef _WIN32
  std::u8string utf8(std::strlen(path), u8'\0');
  std::memcpy(utf8.data(), path, utf8.size());
  return std::filesystem::path(utf8);
#else
  return std::filesystem::path(path);
#endif
}

hivedb::Digest root_of(const hivedb_pin_v1 &pin) {
  hivedb::Digest root;
  std::ranges::copy(pin.root, root.begin());
  return root;
}

hivedb::OpenOptions options(const hivedb_pin_v1 *pin) {
  hivedb::OpenOptions opts;
  if (pin) {
    opts.expected_file_id = pin->file_id;
    opts.expected_root = root_of(*pin);
  }
  return opts;
}

Status publish_snapshot(hivedb_snapshot_v1 **out, hivedb::Snapshot value) {
  if (value.degraded())
    return HIVEDB_CORRUPT;
  *out = new hivedb_snapshot_v1{std::move(value)};
  return HIVEDB_OK;
}

hivedb_row_v1 copy_row(const hivedb::Row &r) noexcept {
  return {r.arrival_seq, r.ingress_ns, r.exchange_ns, r.value};
}

Status copy_receipt(const std::optional<hivedb::Receipt> &receipt,
                    hivedb_receipt_v1 *out) noexcept {
  if (!receipt)
    return HIVEDB_NOT_FOUND;
  *out = {receipt->request_id, receipt->generation, receipt->first_seq, receipt->last_seq, {}};
  std::ranges::copy(receipt->root, out->root);
  return HIVEDB_OK;
}
} // namespace

extern "C" {
uint32_t hivedb_abi_version(void) noexcept { return HIVEDB_ABI_VERSION; }

const char *hivedb_v1_status_name(Status status) noexcept {
  switch (status) {
  case HIVEDB_OK:
    return "ok";
  case HIVEDB_INVALID_INPUT:
    return "invalid_input";
  case HIVEDB_UNSUPPORTED_FEATURE:
    return "unsupported_feature";
  case HIVEDB_CORRUPT:
    return "corrupt";
  case HIVEDB_CAPACITY:
    return "capacity";
  case HIVEDB_STALE_HEAD:
    return "stale_head";
  case HIVEDB_CONFLICT:
    return "conflict";
  case HIVEDB_BUSY:
    return "busy";
  case HIVEDB_IO:
    return "io";
  case HIVEDB_OUTCOME_UNKNOWN:
    return "outcome_unknown";
  case HIVEDB_NOT_FOUND:
    return "not_found";
  case HIVEDB_INTERNAL_ERROR:
    return "internal_error";
  default:
    return "unknown_status";
  }
}

Status hivedb_v1_open(const char *path, const hivedb_pin_v1 *pin,
                      hivedb_snapshot_v1 **out) noexcept {
  if (!out)
    return HIVEDB_INVALID_INPUT;
  *out = nullptr;
  if (!path || !*path)
    return HIVEDB_INVALID_INPUT;
  return guard([&] {
    return publish_snapshot(out,
                            hivedb::plugins::open_closed_snapshot(path_from(path), options(pin)));
  });
}

Status hivedb_v1_decode(const uint8_t *image, U bytes, const hivedb_pin_v1 *pin,
                        hivedb_snapshot_v1 **out) noexcept {
  if (!out)
    return HIVEDB_INVALID_INPUT;
  *out = nullptr;
  if (!image || !bytes)
    return HIVEDB_INVALID_INPUT;
  if (bytes > hivedb::Limits{}.max_bytes || bytes > SIZE_MAX)
    return HIVEDB_CAPACITY;
  return guard([&] {
    return publish_snapshot(
        out, hivedb::decode_exact({image, static_cast<size_t>(bytes)}, options(pin)));
  });
}

void hivedb_v1_close(hivedb_snapshot_v1 *snapshot) noexcept { delete snapshot; }

Status hivedb_v1_info(const hivedb_snapshot_v1 *snapshot, hivedb_info_v1 *out) noexcept {
  if (!snapshot || !out)
    return HIVEDB_INVALID_INPUT;
  const auto &s = snapshot->value;
  *out = {s.stream(),  s.epoch(), s.file_id(), s.generation(), s.rows().size(), {}, {},
          s.version(), 0};
  std::ranges::copy(s.root(), out->root);
  std::ranges::copy(s.logical_digest(), out->logical_digest);
  return HIVEDB_OK;
}

Status hivedb_v1_read(const hivedb_snapshot_v1 *snapshot, U first_seq, U count,
                      hivedb_row_v1 *out) noexcept {
  if (!snapshot || !first_seq || !count || !out)
    return HIVEDB_INVALID_INPUT;
  const auto rows = snapshot->value.rows();
  if (first_seq > rows.size() || count > rows.size() - (first_seq - 1))
    return HIVEDB_NOT_FOUND;
  for (U i = 0; i < count; ++i)
    out[i] = copy_row(rows[first_seq - 1 + i]);
  return HIVEDB_OK;
}

Status hivedb_v1_as_of(const hivedb_snapshot_v1 *snapshot, int64_t exchange_ns, U known_through,
                       hivedb_row_v1 *out) noexcept {
  if (!snapshot || !out)
    return HIVEDB_INVALID_INPUT;
  return guard([&] {
    const auto row = snapshot->value.as_of(exchange_ns, known_through);
    if (!row)
      return HIVEDB_NOT_FOUND;
    *out = copy_row(*row);
    return HIVEDB_OK;
  });
}

Status hivedb_v1_receipt(const hivedb_snapshot_v1 *snapshot, U request_id,
                         hivedb_receipt_v1 *out) noexcept {
  if (!snapshot || !request_id || !out)
    return HIVEDB_INVALID_INPUT;
  return guard([&] { return copy_receipt(snapshot->value.resolve(request_id), out); });
}

#ifdef HIVEDB_READER_ONLY
Status hivedb_v1_create(const char *, U, U, U) noexcept { return HIVEDB_UNSUPPORTED_FEATURE; }
Status hivedb_v1_append(const char *, const hivedb_pin_v1 *, U, const hivedb_row_v1 *, U,
                        hivedb_receipt_v1 *) noexcept {
  return HIVEDB_UNSUPPORTED_FEATURE;
}
Status hivedb_v1_resolve(const char *, U, U, hivedb_receipt_v1 *) noexcept {
  return HIVEDB_UNSUPPORTED_FEATURE;
}
#else
Status hivedb_v1_create(const char *path, U stream, U epoch, U file_id) noexcept {
  if (!path || !*path)
    return HIVEDB_INVALID_INPUT;
  return guard([&] {
    hivedb::create(path_from(path), stream, epoch, file_id);
    return HIVEDB_OK;
  });
}

Status hivedb_v1_append(const char *path, const hivedb_pin_v1 *parent, U request_id,
                        const hivedb_row_v1 *rows, U count, hivedb_receipt_v1 *out) noexcept {
  if (!path || !*path || !parent || !parent->file_id || !request_id || !rows || !count || !out)
    return HIVEDB_INVALID_INPUT;
  if (count > hivedb::max_batch_rows)
    return HIVEDB_CAPACITY;
  return guard([&] {
    // Distinct C and C++ types. Keep any conversion outside the engine's write path.
    std::vector<hivedb::Row> batch;
    batch.reserve(static_cast<size_t>(count));
    for (U i = 0; i < count; ++i) {
      const auto &r = rows[i];
      batch.push_back({r.arrival_seq, r.ingress_ns, r.exchange_ns, r.value});
    }
    return copy_receipt(
        hivedb::append(path_from(path), parent->file_id, root_of(*parent), request_id, batch), out);
  });
}

Status hivedb_v1_resolve(const char *path, U file_id, U request_id,
                         hivedb_receipt_v1 *out) noexcept {
  if (!path || !*path || !file_id || !request_id || !out)
    return HIVEDB_INVALID_INPUT;
  return guard(
      [&] { return copy_receipt(hivedb::resolve(path_from(path), file_id, request_id), out); });
}
#endif
} // extern "C"
