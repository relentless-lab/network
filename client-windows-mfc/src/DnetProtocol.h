#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dnet {

// 与服务器端 `server-openEuler/src/protocol.h` 保持一致
enum class MsgType : uint8_t {
  LOGIN = 1,
  TEXT = 2,
  IMAGE = 3,
  NOTICE = 4,
};

struct Frame {
  MsgType type{};
  std::vector<uint8_t> payload;
};

struct TextMsg {
  std::string from_utf8;
  std::string text_utf8;
};

struct LoginMsg {
  std::string nick_utf8;
};

struct ImageMsg {
  std::string from_utf8;
  std::string filename_utf8;
  std::vector<uint8_t> bytes;
};

namespace detail {

constexpr std::array<uint8_t, 4> kMagic = {'D', 'N', 'E', 'T'};
constexpr uint8_t kVersion = 1;
constexpr size_t kHeaderSize = 12;
constexpr uint32_t kMaxPayloadLen = 64u * 1024u * 1024u;

inline void append_u32_be(std::vector<uint8_t>& out, uint32_t v) {
  out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
  out.push_back(static_cast<uint8_t>(v & 0xFF));
}

inline bool read_u32_be(const std::vector<uint8_t>& buf, size_t off, uint32_t& out) {
  if (off + 4 > buf.size()) return false;
  out = (static_cast<uint32_t>(buf[off]) << 24) | (static_cast<uint32_t>(buf[off + 1]) << 16) |
        (static_cast<uint32_t>(buf[off + 2]) << 8) | (static_cast<uint32_t>(buf[off + 3]));
  return true;
}

inline void append_string(std::vector<uint8_t>& out, const std::string& s) {
  append_u32_be(out, static_cast<uint32_t>(s.size()));
  out.insert(out.end(), s.begin(), s.end());
}

inline bool read_string(const std::vector<uint8_t>& payload, size_t& off, std::string& out) {
  uint32_t n = 0;
  if (!read_u32_be(payload, off, n)) return false;
  off += 4;
  if (off + n > payload.size()) return false;
  out.assign(reinterpret_cast<const char*>(payload.data() + off), n);
  off += n;
  return true;
}

inline std::optional<size_t> find_magic_offset(const std::vector<uint8_t>& buf) {
  if (buf.size() < kMagic.size()) return std::nullopt;
  auto it = std::search(buf.begin(), buf.end(), kMagic.begin(), kMagic.end());
  if (it == buf.end()) return std::nullopt;
  return static_cast<size_t>(std::distance(buf.begin(), it));
}

}  // namespace detail

inline std::vector<uint8_t> build_frame(MsgType type, const std::vector<uint8_t>& payload) {
  std::vector<uint8_t> out;
  out.reserve(detail::kHeaderSize + payload.size());
  out.insert(out.end(), detail::kMagic.begin(), detail::kMagic.end());
  out.push_back(detail::kVersion);
  out.push_back(static_cast<uint8_t>(type));
  out.push_back(0);
  out.push_back(0);
  detail::append_u32_be(out, static_cast<uint32_t>(payload.size()));
  out.insert(out.end(), payload.begin(), payload.end());
  return out;
}

inline std::vector<uint8_t> pack_login(const LoginMsg& msg) {
  std::vector<uint8_t> p;
  detail::append_string(p, msg.nick_utf8);
  return build_frame(MsgType::LOGIN, p);
}

inline std::vector<uint8_t> pack_text(const TextMsg& msg) {
  std::vector<uint8_t> p;
  detail::append_string(p, msg.from_utf8);
  detail::append_string(p, msg.text_utf8);
  return build_frame(MsgType::TEXT, p);
}

inline std::vector<uint8_t> pack_notice_utf8(const std::string& notice_utf8) {
  std::vector<uint8_t> p;
  detail::append_string(p, notice_utf8);
  return build_frame(MsgType::NOTICE, p);
}

inline std::vector<uint8_t> pack_image(const ImageMsg& msg) {
  std::vector<uint8_t> p;
  detail::append_string(p, msg.from_utf8);
  detail::append_string(p, msg.filename_utf8);
  detail::append_u32_be(p, static_cast<uint32_t>(msg.bytes.size()));
  p.insert(p.end(), msg.bytes.begin(), msg.bytes.end());
  return build_frame(MsgType::IMAGE, p);
}

inline std::optional<LoginMsg> parse_login_payload(const std::vector<uint8_t>& payload) {
  size_t off = 0;
  LoginMsg m;
  if (!detail::read_string(payload, off, m.nick_utf8)) return std::nullopt;
  if (off != payload.size()) return std::nullopt;
  return m;
}

inline std::optional<TextMsg> parse_text_payload(const std::vector<uint8_t>& payload) {
  size_t off = 0;
  TextMsg m;
  if (!detail::read_string(payload, off, m.from_utf8)) return std::nullopt;
  if (!detail::read_string(payload, off, m.text_utf8)) return std::nullopt;
  if (off != payload.size()) return std::nullopt;
  return m;
}

inline std::optional<ImageMsg> parse_image_payload(const std::vector<uint8_t>& payload) {
  size_t off = 0;
  ImageMsg m;
  if (!detail::read_string(payload, off, m.from_utf8)) return std::nullopt;
  if (!detail::read_string(payload, off, m.filename_utf8)) return std::nullopt;
  uint32_t n = 0;
  if (!detail::read_u32_be(payload, off, n)) return std::nullopt;
  off += 4;
  if (off + n > payload.size()) return std::nullopt;
  m.bytes.assign(payload.begin() + static_cast<std::ptrdiff_t>(off),
                 payload.begin() + static_cast<std::ptrdiff_t>(off + n));
  off += n;
  if (off != payload.size()) return std::nullopt;
  return m;
}

inline std::optional<std::string> parse_notice_payload(const std::vector<uint8_t>& payload) {
  size_t off = 0;
  std::string s;
  if (!detail::read_string(payload, off, s)) return std::nullopt;
  if (off != payload.size()) return std::nullopt;
  return s;
}

inline std::optional<Frame> try_parse_frame_from_buffer(std::vector<uint8_t>& inout_buffer) {
  // magic 对齐
  if (inout_buffer.size() >= detail::kMagic.size()) {
    if (!(inout_buffer[0] == detail::kMagic[0] && inout_buffer[1] == detail::kMagic[1] &&
          inout_buffer[2] == detail::kMagic[2] && inout_buffer[3] == detail::kMagic[3])) {
      auto off = detail::find_magic_offset(inout_buffer);
      if (!off) {
        if (inout_buffer.size() > 3) inout_buffer.erase(inout_buffer.begin(), inout_buffer.end() - 3);
        return std::nullopt;
      }
      if (*off > 0) inout_buffer.erase(inout_buffer.begin(), inout_buffer.begin() + static_cast<std::ptrdiff_t>(*off));
    }
  }

  if (inout_buffer.size() < detail::kHeaderSize) return std::nullopt;

  if (inout_buffer[4] != detail::kVersion) {
    inout_buffer.erase(inout_buffer.begin());
    return std::nullopt;
  }

  uint8_t type_u8 = inout_buffer[5];
  uint32_t payload_len = (static_cast<uint32_t>(inout_buffer[8]) << 24) | (static_cast<uint32_t>(inout_buffer[9]) << 16) |
                         (static_cast<uint32_t>(inout_buffer[10]) << 8) | (static_cast<uint32_t>(inout_buffer[11]));
  if (payload_len > detail::kMaxPayloadLen) {
    inout_buffer.erase(inout_buffer.begin(), inout_buffer.begin() + 4);
    return std::nullopt;
  }

  size_t total = detail::kHeaderSize + static_cast<size_t>(payload_len);
  if (inout_buffer.size() < total) return std::nullopt;

  Frame f;
  f.type = static_cast<MsgType>(type_u8);
  f.payload.assign(inout_buffer.begin() + static_cast<std::ptrdiff_t>(detail::kHeaderSize),
                   inout_buffer.begin() + static_cast<std::ptrdiff_t>(total));
  inout_buffer.erase(inout_buffer.begin(), inout_buffer.begin() + static_cast<std::ptrdiff_t>(total));
  return f;
}

}  // namespace dnet


