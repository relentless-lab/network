#pragma once

#include "DnetProtocol.h"

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include <winsock2.h>
#include <windows.h>

namespace dnet {

struct ImageEvent {
  std::wstring from;
  std::wstring filename;
  std::wstring saved_path;  // 接收后保存到临时目录的路径
};

class DnetClient {
 public:
  DnetClient();
  ~DnetClient();

  DnetClient(const DnetClient&) = delete;
  DnetClient& operator=(const DnetClient&) = delete;

  void SetNotifyHwnd(HWND hwnd);

  bool Connect(const std::string& host, uint16_t port);
  void Disconnect();
  bool IsConnected() const;

  bool SendLoginUtf8(const std::string& nick_utf8);
  bool SendTextUtf8(const std::string& text_utf8);
  bool SendImageFile(const std::wstring& path);  // 读取文件，作为 IMAGE 发送

 private:
  bool send_all(const std::vector<uint8_t>& bytes);
  void recv_loop();
  void post_text_line(const std::wstring& line);

  SOCKET sock_ = INVALID_SOCKET;
  std::atomic<bool> running_{false};
  std::thread th_;
  HWND notify_hwnd_ = nullptr;
  std::string nick_utf8_ = "anonymous";
  std::vector<uint8_t> inbuf_;
};

}  // namespace dnet


