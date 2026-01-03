#include "protocol.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace dnet {

namespace {

constexpr std::array<uint8_t, 4> kMagic = {'D', 'N', 'E', 'T'};
constexpr uint8_t kVersion = 1;
constexpr size_t kHeaderSize = 12;
constexpr uint32_t kMaxPayloadLen = 64u * 1024u * 1024u;  // 64 MiB

static void append_u32_be(std::vector<uint8_t>& out, uint32_t v) {
  out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
  out.push_back(static_cast<uint8_t>(v & 0xFF));
}

static bool read_u32_be(const std::vector<uint8_t>& buf, size_t off, uint32_t& out) {
  if (off + 4 > buf.size()) return false;
  out = (static_cast<uint32_t>(buf[off]) << 24) | (static_cast<uint32_t>(buf[off + 1]) << 16) |
        (static_cast<uint32_t>(buf[off + 2]) << 8) | (static_cast<uint32_t>(buf[off + 3]));
  return true;
}

static void append_bytes(std::vector<uint8_t>& out, const std::vector<uint8_t>& b) {
  out.insert(out.end(), b.begin(), b.end());
}

static void append_string(std::vector<uint8_t>& out, const std::string& s) {
  if (s.size() > std::numeric_limits<uint32_t>::max()) return;
  append_u32_be(out, static_cast<uint32_t>(s.size()));
  out.insert(out.end(), s.begin(), s.end());
}

static bool read_string(const std::vector<uint8_t>& payload, size_t& off, std::string& out) {
  uint32_t n = 0;
  if (!read_u32_be(payload, off, n)) return false;
  off += 4;
  if (off + n > payload.size()) return false;
  out.assign(reinterpret_cast<const char*>(payload.data() + off), n);
  off += n;
  return true;
}

static std::vector<uint8_t> build_payload_login(const LoginMsg& msg) {
  std::vector<uint8_t> p;
  append_string(p, msg.nick_utf8);
  return p;
}

static std::vector<uint8_t> build_payload_text(const TextMsg& msg) {
  std::vector<uint8_t> p;
  append_string(p, msg.from_utf8);
  append_string(p, msg.text_utf8);
  return p;
}

static std::vector<uint8_t> build_payload_notice(const std::string& notice_utf8) {
  std::vector<uint8_t> p;
  append_string(p, notice_utf8);
  return p;
}

static std::vector<uint8_t> build_payload_image(const ImageMsg& msg) {
  std::vector<uint8_t> p;
  append_string(p, msg.from_utf8);
  append_string(p, msg.filename_utf8);
  if (msg.bytes.size() > std::numeric_limits<uint32_t>::max()) return {};
  append_u32_be(p, static_cast<uint32_t>(msg.bytes.size()));
  append_bytes(p, msg.bytes);
  return p;
}

static std::optional<size_t> find_magic_offset(const std::vector<uint8_t>& buf) {
  if (buf.size() < kMagic.size()) return std::nullopt;
  auto it = std::search(buf.begin(), buf.end(), kMagic.begin(), kMagic.end());
  if (it == buf.end()) return std::nullopt;
  return static_cast<size_t>(std::distance(buf.begin(), it));
}

}  // namespace

std::vector<uint8_t> build_frame(MsgType type, const std::vector<uint8_t>& payload) {
  std::vector<uint8_t> out;
  out.reserve(kHeaderSize + payload.size());
  out.insert(out.end(), kMagic.begin(), kMagic.end());
  out.push_back(kVersion);
  out.push_back(static_cast<uint8_t>(type));
  out.push_back(0);
  out.push_back(0);
  append_u32_be(out, static_cast<uint32_t>(payload.size()));
  append_bytes(out, payload);
  return out;
}

std::vector<uint8_t> pack_login(const LoginMsg& msg) {
  return build_frame(MsgType::LOGIN, build_payload_login(msg));
}

std::vector<uint8_t> pack_text(const TextMsg& msg) { return build_frame(MsgType::TEXT, build_payload_text(msg)); }

std::vector<uint8_t> pack_notice_utf8(const std::string& notice_utf8) {
  return build_frame(MsgType::NOTICE, build_payload_notice(notice_utf8));
}

std::vector<uint8_t> pack_image(const ImageMsg& msg) {
  return build_frame(MsgType::IMAGE, build_payload_image(msg));
}

std::optional<LoginMsg> parse_login_payload(const std::vector<uint8_t>& payload) {
  size_t off = 0;
  LoginMsg m;
  if (!read_string(payload, off, m.nick_utf8)) return std::nullopt;
  if (off != payload.size()) return std::nullopt;
  return m;
}

std::optional<TextMsg> parse_text_payload(const std::vector<uint8_t>& payload) {
  size_t off = 0;
  TextMsg m;
  if (!read_string(payload, off, m.from_utf8)) return std::nullopt;
  if (!read_string(payload, off, m.text_utf8)) return std::nullopt;
  if (off != payload.size()) return std::nullopt;
  return m;
}

std::optional<ImageMsg> parse_image_payload(const std::vector<uint8_t>& payload) {
  size_t off = 0;
  ImageMsg m;
  if (!read_string(payload, off, m.from_utf8)) return std::nullopt;
  if (!read_string(payload, off, m.filename_utf8)) return std::nullopt;
  uint32_t n = 0;
  if (!read_u32_be(payload, off, n)) return std::nullopt;
  off += 4;
  if (off + n > payload.size()) return std::nullopt;
  m.bytes.assign(payload.begin() + static_cast<std::ptrdiff_t>(off),
                 payload.begin() + static_cast<std::ptrdiff_t>(off + n));
  off += n;
  if (off != payload.size()) return std::nullopt;
  return m;
}

std::optional<std::string> parse_notice_payload(const std::vector<uint8_t>& payload) {
  size_t off = 0;
  std::string s;
  if (!read_string(payload, off, s)) return std::nullopt;
  if (off != payload.size()) return std::nullopt;
  return s;
}

std::optional<Frame> try_parse_frame_from_buffer(std::vector<uint8_t>& inout_buffer) {
  // Resync to magic if needed.
  if (inout_buffer.size() >= kMagic.size()) {
    if (!(inout_buffer[0] == kMagic[0] && inout_buffer[1] == kMagic[1] && inout_buffer[2] == kMagic[2] &&
          inout_buffer[3] == kMagic[3])) {
      auto off = find_magic_offset(inout_buffer);
      if (!off) {
        // Keep last 3 bytes to allow magic spanning boundary.
        if (inout_buffer.size() > 3) inout_buffer.erase(inout_buffer.begin(), inout_buffer.end() - 3);
        return std::nullopt;
      }
      if (*off > 0) inout_buffer.erase(inout_buffer.begin(), inout_buffer.begin() + static_cast<std::ptrdiff_t>(*off));
    }
  }

  if (inout_buffer.size() < kHeaderSize) return std::nullopt;

  // Header parse (we already aligned to magic).
  if (!(inout_buffer[0] == kMagic[0] && inout_buffer[1] == kMagic[1] && inout_buffer[2] == kMagic[2] &&
        inout_buffer[3] == kMagic[3])) {
    // Shouldn't happen due to resync, but be safe.
    inout_buffer.erase(inout_buffer.begin());
    return std::nullopt;
  }

  uint8_t version = inout_buffer[4];
  uint8_t type_u8 = inout_buffer[5];
  if (version != kVersion) {
    // Drop this byte and resync later.
    inout_buffer.erase(inout_buffer.begin());
    return std::nullopt;
  }

  uint32_t payload_len = 0;
  payload_len = (static_cast<uint32_t>(inout_buffer[8]) << 24) | (static_cast<uint32_t>(inout_buffer[9]) << 16) |
                (static_cast<uint32_t>(inout_buffer[10]) << 8) | (static_cast<uint32_t>(inout_buffer[11]));

  if (payload_len > kMaxPayloadLen) {
    // Likely corrupt stream; drop some bytes to resync.
    inout_buffer.erase(inout_buffer.begin(), inout_buffer.begin() + 4);
    return std::nullopt;
  }

  const size_t total = kHeaderSize + static_cast<size_t>(payload_len);
  if (inout_buffer.size() < total) return std::nullopt;

  Frame f;
  f.type = static_cast<MsgType>(type_u8);
  f.payload.assign(inout_buffer.begin() + static_cast<std::ptrdiff_t>(kHeaderSize),
                   inout_buffer.begin() + static_cast<std::ptrdiff_t>(total));
  inout_buffer.erase(inout_buffer.begin(), inout_buffer.begin() + static_cast<std::ptrdiff_t>(total));
  return f;
}

}  // namespace dnet


