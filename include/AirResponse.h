#pragma once
#include <Arduino.h>
#include <miniz.h>  // ESP32 ROM inflater, already included with the pinned core.
#include <memory>
#include <new>
#include <esp_heap_caps.h>

namespace AirResponse {
constexpr size_t COMPRESSED_LIMIT = 12288;
constexpr size_t JSON_LIMIT = 32768;

// HTTPClient::writeToStream decodes transfer framing (including chunked bodies).
// Bound the payload instead of growing a String without a limit.
class Sink : public Stream {
 public:
  std::unique_ptr<uint8_t[]> bytes;
  size_t size = 0;
  size_t allocated = 0;
  bool overflow = false, allocationFailed = false;
  explicit Sink(int declaredLength = -1) {
    size_t initial = declaredLength > 0 && size_t(declaredLength) <= COMPRESSED_LIMIT
      ? size_t(declaredLength) : 1024;
    reserve(initial);
  }
  using Print::write;
  size_t write(uint8_t value) override { return write(&value, 1); }
  size_t write(const uint8_t* data, size_t length) override {
    if (!length) return 0;
    if (length > COMPRESSED_LIMIT - size) { overflow = true; return 0; }
    if (!reserve(size + length)) return 0;
    memcpy(bytes.get() + size, data, length); size += length; return length;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
 private:
  bool reserve(size_t needed) {
    if (needed <= allocated) return true;
    size_t target = allocated ? allocated : needed;
    while (target < needed) target = target > COMPRESSED_LIMIT / 2 ? COMPRESSED_LIMIT : target * 2;
    std::unique_ptr<uint8_t[]> next{new (std::nothrow) uint8_t[target]};
    if (!next) { allocationFailed = true; return false; }
    if (size) memcpy(next.get(), bytes.get(), size);
    bytes.swap(next); allocated = target; return true;
  }
};
// Only the single weather worker calls gunzip. Reserve this ~11 KB state in
// static RAM from boot, rather than demanding a large contiguous heap block
// after repeated Wi-Fi / TLS / web allocations. It never lives on task stack.
inline tinfl_decompressor& inflaterWorkspace() {
  static tinfl_decompressor state{};
  return state;
}
inline uint32_t le32(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
// RFC 1952 / ISO 3309 CRC-32, independent of chip-specific ROM CRC aliases.
constexpr uint32_t gzipCrc32(const uint8_t* bytes, size_t count) {
  uint32_t crc = 0xffffffffU;
  for (size_t i = 0; i < count; ++i) {
    crc ^= bytes[i];
    for (int bit = 0; bit < 8; ++bit)
      crc = (crc >> 1) ^ ((crc & 1U) ? 0xedb88320U : 0U);
  }
  return ~crc;
}
constexpr uint8_t CRC_CHECK[] = {'1','2','3','4','5','6','7','8','9'};
static_assert(gzipCrc32(CRC_CHECK, sizeof(CRC_CHECK)) == 0xcbf43926U, "gzip CRC-32 check vector");
inline bool gunzip(const uint8_t* source, size_t size, std::unique_ptr<uint8_t[]>& output,
                   size_t& written, char* message, size_t capacity) {
  written = 0;
  output.reset();
  if (!source || size < 18) {
    snprintf(message, capacity, "Air gzip truncated: %u bytes", unsigned(size)); return false;
  }
  if (source[0] != 0x1f || source[1] != 0x8b || source[2] != 8 || (source[3] & 0xe0)) {
    snprintf(message, capacity, "Air gzip header invalid: %02x %02x %02x %02x", source[0], source[1], source[2], source[3]);
    return false;
  }
  const size_t end = size - 8;
  const uint8_t flags = source[3]; size_t pos = 10;
  if (flags & 4) {
    if (pos + 2 > end) {
      snprintf(message, capacity, "Air gzip extra header truncated"); return false;
    }
    size_t extra = source[pos] | (size_t(source[pos + 1]) << 8); pos += 2;
    if (extra > end - pos) {
      snprintf(message, capacity, "Air gzip extra data truncated"); return false;
    }
    pos += extra;
  }
  for (uint8_t mask : {uint8_t(8), uint8_t(16)}) if (flags & mask) {
    while (pos < end && source[pos]) ++pos;
    if (pos >= end) {
      snprintf(message, capacity, "Air gzip name / comment truncated"); return false;
    }
    ++pos;
  }
  if (flags & 2) {
    if (pos + 2 > end) {
      snprintf(message, capacity, "Air gzip header CRC truncated"); return false;
    }
    uint16_t checksum = source[pos] | (uint16_t(source[pos + 1]) << 8);
    if (uint16_t(gzipCrc32(source, pos)) != checksum) {
      snprintf(message, capacity, "Air gzip header CRC mismatch"); return false;
    }
    pos += 2;
  }
  size_t expected = le32(source + size - 4);
  if (pos >= end) { snprintf(message, capacity, "Air gzip missing DEFLATE data"); return false; }
  if (!expected || expected > JSON_LIMIT) {
    snprintf(message, capacity, "Air gzip JSON length %u exceeds valid range 1..%u", unsigned(expected), unsigned(JSON_LIMIT));
    return false;
  }
  output.reset(new (std::nothrow) uint8_t[expected + 1]);
  if (!output) {
    snprintf(message, capacity, "Air gzip JSON allocation failed: need=%u free=%u largest=%u",
             unsigned(expected + 1), unsigned(heap_caps_get_free_size(MALLOC_CAP_8BIT)),
             unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)));
    return false;
  }
  tinfl_decompressor& state = inflaterWorkspace();
  tinfl_init(&state);
  // Give the final end-of-block symbol one byte of output headroom. Accept a
  // completed stream only when its actual length and RFC 1952 CRC both match.
  size_t inputBytes = end - pos, outputBytes = expected + 1;
  tinfl_status status = tinfl_decompress(&state, source + pos, &inputBytes,
    output.get(), output.get(), &outputBytes, TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  if (status != TINFL_STATUS_DONE) {
    snprintf(message, capacity, "Air gzip DEFLATE st=%d in=%u/%u out=%u/%u", int(status),
             unsigned(inputBytes), unsigned(end-pos), unsigned(outputBytes), unsigned(expected));
    output.reset(); return false;
  }
  if (outputBytes != expected) {
    snprintf(message, capacity, "Air gzip length mismatch: %u/%u", unsigned(outputBytes), unsigned(expected));
    output.reset(); return false;
  }
  uint32_t actualCrc = gzipCrc32(output.get(), outputBytes), expectedCrc = le32(source + end);
  if (actualCrc != expectedCrc) {
    snprintf(message, capacity, "Air gzip CRC mismatch: %08lx/%08lx", (unsigned long)actualCrc, (unsigned long)expectedCrc);
    output.reset(); return false;
  }
  written = outputBytes; output[written] = 0; return true;
}
}
