#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dnet {

// TCP framing header (12 bytes total):
// magic "DNET" (4) | version (1) | type (1) | reserved (2) | payload_len (4)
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

// Build framed bytes to send on TCP
std::vector<uint8_t> pack_login(const LoginMsg& msg);
std::vector<uint8_t> pack_text(const TextMsg& msg);
std::vector<uint8_t> pack_notice_utf8(const std::string& notice_utf8);
std::vector<uint8_t> pack_image(const ImageMsg& msg);

// Parse payloads after framing is extracted
std::optional<LoginMsg> parse_login_payload(const std::vector<uint8_t>& payload);
std::optional<TextMsg> parse_text_payload(const std::vector<uint8_t>& payload);
std::optional<ImageMsg> parse_image_payload(const std::vector<uint8_t>& payload);
std::optional<std::string> parse_notice_payload(const std::vector<uint8_t>& payload);

// Framing helpers (pure bytes)
std::vector<uint8_t> build_frame(MsgType type, const std::vector<uint8_t>& payload);
std::optional<Frame> try_parse_frame_from_buffer(std::vector<uint8_t>& inout_buffer);

}  // namespace dnet


