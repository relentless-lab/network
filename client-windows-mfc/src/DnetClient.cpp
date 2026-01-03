#include "DnetClient.h"

#include "ChatMessages.h"
#include "Utf8Util.h"

#include <Shlwapi.h>
#pragma comment(lib, "Shlwapi.lib")

#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <sstream>

#pragma comment(lib, "Ws2_32.lib")

namespace dnet {

namespace {

static std::wstring basename_of(const std::wstring& path) {
  wchar_t fname[_MAX_FNAME] = {0};
  wchar_t ext[_MAX_EXT] = {0};
  _wsplitpath_s(path.c_str(), nullptr, 0, nullptr, 0, fname, _MAX_FNAME, ext, _MAX_EXT);
  std::wstring out = fname;
  out += ext;
  if (out.empty()) out = L"image.bin";
  return out;
}

static std::wstring save_to_temp(const std::wstring& filename, const std::vector<uint8_t>& bytes) {
  wchar_t tmpDir[MAX_PATH] = {0};
  if (::GetTempPathW(MAX_PATH, tmpDir) == 0) return L"";

  wchar_t tmpFile[MAX_PATH] = {0};
  if (::GetTempFileNameW(tmpDir, L"dnt", 0, tmpFile) == 0) return L"";

  // 尽量保留原扩展名（便于 CImage/GDI+ 识别）
  std::wstring out = tmpFile;
  std::wstring ext = ::PathFindExtensionW(filename.c_str());
  if (!ext.empty()) {
    out += ext;
  }

  // GetTempFileName 已经创建了 tmpFile，占位文件。我们最终写入 out（可能带扩展名），所以删除占位文件避免垃圾。
  ::DeleteFileW(tmpFile);

  std::ofstream ofs(out, std::ios::binary);
  if (!ofs) return L"";
  ofs.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  ofs.close();
  return out;
}

}  // namespace

DnetClient::DnetClient() {
  WSADATA wsa{};
  (void)::WSAStartup(MAKEWORD(2, 2), &wsa);
}

DnetClient::~DnetClient() {
  Disconnect();
  ::WSACleanup();
}

void DnetClient::SetNotifyHwnd(HWND hwnd) { notify_hwnd_ = hwnd; }

bool DnetClient::Connect(const std::string& host, uint16_t port) {
  Disconnect();

  sock_ = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (sock_ == INVALID_SOCKET) return false;

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);
  addr.sin_addr.s_addr = ::inet_addr(host.c_str());
  if (addr.sin_addr.s_addr == INADDR_NONE) {
    closesocket(sock_);
    sock_ = INVALID_SOCKET;
    return false;
  }

  if (::connect(sock_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
    closesocket(sock_);
    sock_ = INVALID_SOCKET;
    return false;
  }

  running_.store(true);
  th_ = std::thread([this]() { recv_loop(); });
  return true;
}

void DnetClient::Disconnect() {
  running_.store(false);

  if (sock_ != INVALID_SOCKET) {
    ::shutdown(sock_, SD_BOTH);
    ::closesocket(sock_);
    sock_ = INVALID_SOCKET;
  }

  if (th_.joinable()) th_.join();
  inbuf_.clear();
}

bool DnetClient::IsConnected() const { return sock_ != INVALID_SOCKET; }

bool DnetClient::send_all(const std::vector<uint8_t>& bytes) {
  if (sock_ == INVALID_SOCKET) return false;
  size_t sent = 0;
  while (sent < bytes.size()) {
    int n = ::send(sock_, reinterpret_cast<const char*>(bytes.data() + sent), static_cast<int>(bytes.size() - sent), 0);
    if (n > 0) {
      sent += static_cast<size_t>(n);
      continue;
    }
    return false;
  }
  return true;
}

bool DnetClient::SendLoginUtf8(const std::string& nick_utf8) {
  nick_utf8_ = nick_utf8.empty() ? "anonymous" : nick_utf8;
  return send_all(pack_login(LoginMsg{nick_utf8_}));
}

bool DnetClient::SendTextUtf8(const std::string& text_utf8) {
  TextMsg m;
  m.from_utf8 = nick_utf8_;
  m.text_utf8 = text_utf8;
  return send_all(pack_text(m));
}

bool DnetClient::SendImageFile(const std::wstring& path) {
  std::ifstream ifs(path, std::ios::binary);
  if (!ifs) return false;

  std::vector<uint8_t> bytes;
  ifs.seekg(0, std::ios::end);
  auto sz = ifs.tellg();
  if (sz <= 0) return false;
  if (sz > static_cast<std::streamoff>(16 * 1024 * 1024)) {
    // 演示建议：先限制到 16MiB，避免 UI 卡顿/内存暴涨
    return false;
  }
  ifs.seekg(0, std::ios::beg);
  bytes.resize(static_cast<size_t>(sz));
  ifs.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));

  ImageMsg m;
  m.from_utf8 = nick_utf8_;
  m.filename_utf8 = wide_to_utf8(basename_of(path));
  m.bytes = std::move(bytes);
  return send_all(pack_image(m));
}

void DnetClient::post_text_line(const std::wstring& line) {
  if (!notify_hwnd_) return;
  auto* p = new std::wstring(line);
  ::PostMessageW(notify_hwnd_, WM_DNET_TEXT, 0, reinterpret_cast<LPARAM>(p));
}

void DnetClient::recv_loop() {
  post_text_line(L"[系统] 网络接收线程已启动");

  char tmp[8192];
  while (running_.load()) {
    int n = ::recv(sock_, tmp, sizeof(tmp), 0);
    if (n == 0) break;
    if (n < 0) break;

    inbuf_.insert(inbuf_.end(), reinterpret_cast<uint8_t*>(tmp), reinterpret_cast<uint8_t*>(tmp) + n);

    while (true) {
      auto fopt = try_parse_frame_from_buffer(inbuf_);
      if (!fopt) break;

      const auto& f = *fopt;
      if (f.type == MsgType::TEXT) {
        auto msg = parse_text_payload(f.payload);
        if (!msg) continue;
        std::wstringstream ss;
        ss << L"[" << utf8_to_wide(msg->from_utf8) << L"] " << utf8_to_wide(msg->text_utf8);
        post_text_line(ss.str());
        continue;
      }
      if (f.type == MsgType::NOTICE) {
        auto s = parse_notice_payload(f.payload);
        if (!s) continue;
        std::wstring line = L"[系统] " + utf8_to_wide(*s);
        post_text_line(line);
        continue;
      }
      if (f.type == MsgType::IMAGE) {
        auto msg = parse_image_payload(f.payload);
        if (!msg) continue;
        ImageEvent* ev = new ImageEvent();
        ev->from = utf8_to_wide(msg->from_utf8);
        ev->filename = utf8_to_wide(msg->filename_utf8);
        ev->saved_path = save_to_temp(ev->filename, msg->bytes);
        if (notify_hwnd_) {
          ::PostMessageW(notify_hwnd_, WM_DNET_IMAGE, 0, reinterpret_cast<LPARAM>(ev));
        } else {
          delete ev;
        }
        continue;
      }
      // LOGIN/未知类型：客户端忽略
    }
  }

  post_text_line(L"[系统] 网络已断开");
  running_.store(false);
}

}  // namespace dnet


