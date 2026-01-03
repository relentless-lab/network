#include "protocol.h"
#include "util.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <iostream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace dnet {

namespace {

static bool set_reuseaddr(int fd) {
  int yes = 1;
  return ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) == 0;
}

static bool send_all(int fd, const std::vector<uint8_t>& bytes) {
  size_t sent = 0;
  while (sent < bytes.size()) {
    ssize_t n = ::send(fd, bytes.data() + sent, bytes.size() - sent, 0);
    if (n > 0) {
      sent += static_cast<size_t>(n);
      continue;
    }
    if (n == 0) return false;
    if (errno == EINTR) continue;
    return false;
  }
  return true;
}

struct Client {
  int fd = -1;
  std::string nick = "anonymous";
  bool logged_in = false;
  std::vector<uint8_t> inbuf;
};

static void close_fd(int& fd) {
  if (fd >= 0) ::close(fd);
  fd = -1;
}

}  // namespace

int run_server(const std::string& host, uint16_t port) {
  int listen_fd = ::socket(AF_INET, SOCK_STREAM, 0);
  if (listen_fd < 0) {
    std::cerr << "socket() failed: " << std::strerror(errno) << "\n";
    return 1;
  }
  set_reuseaddr(listen_fd);

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);
  if (::inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
    std::cerr << "inet_pton() failed for host=" << host << "\n";
    close_fd(listen_fd);
    return 1;
  }

  if (::bind(listen_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
    std::cerr << "bind() failed: " << std::strerror(errno) << "\n";
    close_fd(listen_fd);
    return 1;
  }

  if (::listen(listen_fd, 128) != 0) {
    std::cerr << "listen() failed: " << std::strerror(errno) << "\n";
    close_fd(listen_fd);
    return 1;
  }

  std::cout << "[" << now_time_string() << "] listening on " << host << ":" << port << "\n";

  std::vector<Client> clients;

  auto broadcast = [&](int from_fd, const std::vector<uint8_t>& framed) {
    for (auto& c : clients) {
      if (c.fd < 0) continue;
      if (c.fd == from_fd) continue;  // 按实验要求：转发给“其他”在线客户端
      if (!send_all(c.fd, framed)) {
        std::cerr << "[" << now_time_string() << "] send failed, closing client fd=" << c.fd << "\n";
        close_fd(c.fd);
      }
    }
  };

  auto remove_closed = [&]() {
    clients.erase(std::remove_if(clients.begin(), clients.end(), [](const Client& c) { return c.fd < 0; }),
                  clients.end());
  };

  while (true) {
    std::vector<pollfd> pfds;
    pfds.reserve(1 + clients.size());
    pfds.push_back(pollfd{listen_fd, POLLIN, 0});
    for (const auto& c : clients) {
      if (c.fd < 0) continue;
      pfds.push_back(pollfd{c.fd, static_cast<short>(POLLIN | POLLERR | POLLHUP), 0});
    }

    int rc = ::poll(pfds.data(), pfds.size(), 1000);
    if (rc < 0) {
      if (errno == EINTR) continue;
      std::cerr << "poll() failed: " << std::strerror(errno) << "\n";
      break;
    }

    // Accept new clients.
    if (!pfds.empty() && (pfds[0].revents & POLLIN)) {
      sockaddr_in peer{};
      socklen_t peer_len = sizeof(peer);
      int cfd = ::accept(listen_fd, reinterpret_cast<sockaddr*>(&peer), &peer_len);
      if (cfd >= 0) {
        char ip[INET_ADDRSTRLEN] = {0};
        ::inet_ntop(AF_INET, &peer.sin_addr, ip, sizeof(ip));
        std::cout << "[" << now_time_string() << "] accepted fd=" << cfd << " from " << ip << ":" << ntohs(peer.sin_port)
                  << "\n";
        clients.push_back(Client{cfd});

        // 提示新客户端先登录
        (void)send_all(cfd, pack_notice_utf8("已连接服务器，请先发送 LOGIN（昵称）"));
      }
    }

    // Handle client events. Note: pfds indices shift because we rebuilt pfds list.
    size_t pidx = 1;
    for (auto& c : clients) {
      if (c.fd < 0) continue;
      if (pidx >= pfds.size()) break;
      auto re = pfds[pidx].revents;
      pidx++;

      if (re & (POLLERR | POLLHUP)) {
        std::cout << "[" << now_time_string() << "] client hangup fd=" << c.fd << "\n";
        std::string left = c.nick + " 离开了聊天室";
        close_fd(c.fd);
        broadcast(-1, pack_notice_utf8(left));
        continue;
      }

      if (!(re & POLLIN)) continue;

      uint8_t tmp[8192];
      ssize_t n = ::recv(c.fd, tmp, sizeof(tmp), 0);
      if (n == 0) {
        std::cout << "[" << now_time_string() << "] client closed fd=" << c.fd << "\n";
        std::string left = c.nick + " 离开了聊天室";
        close_fd(c.fd);
        broadcast(-1, pack_notice_utf8(left));
        continue;
      }
      if (n < 0) {
        if (errno == EINTR) continue;
        std::cerr << "[" << now_time_string() << "] recv failed fd=" << c.fd << ": " << std::strerror(errno) << "\n";
        std::string left = c.nick + " 离开了聊天室";
        close_fd(c.fd);
        broadcast(-1, pack_notice_utf8(left));
        continue;
      }

      c.inbuf.insert(c.inbuf.end(), tmp, tmp + n);

      while (true) {
        auto frame_opt = try_parse_frame_from_buffer(c.inbuf);
        if (!frame_opt) break;
        const auto& frame = *frame_opt;

        switch (frame.type) {
          case MsgType::LOGIN: {
            auto msg = parse_login_payload(frame.payload);
            if (!msg) {
              (void)send_all(c.fd, pack_notice_utf8("LOGIN 格式错误"));
              break;
            }
            c.nick = msg->nick_utf8.empty() ? "anonymous" : msg->nick_utf8;
            c.logged_in = true;
            (void)send_all(c.fd, pack_notice_utf8("登录成功，当前昵称：" + c.nick));
            broadcast(c.fd, pack_notice_utf8(c.nick + " 加入了聊天室"));
            break;
          }
          case MsgType::TEXT: {
            auto msg = parse_text_payload(frame.payload);
            if (!msg) {
              (void)send_all(c.fd, pack_notice_utf8("TEXT 格式错误"));
              break;
            }
            if (!c.logged_in) {
              (void)send_all(c.fd, pack_notice_utf8("请先 LOGIN（昵称）再发言"));
              break;
            }
            TextMsg out;
            out.from_utf8 = c.nick;
            out.text_utf8 = msg->text_utf8;
            broadcast(c.fd, pack_text(out));
            std::cout << "[" << now_time_string() << "] <" << c.nick << "> " << out.text_utf8 << "\n";
            break;
          }
          case MsgType::IMAGE: {
            auto msg = parse_image_payload(frame.payload);
            if (!msg) {
              (void)send_all(c.fd, pack_notice_utf8("IMAGE 格式错误"));
              break;
            }
            if (!c.logged_in) {
              (void)send_all(c.fd, pack_notice_utf8("请先 LOGIN（昵称）再发送图片"));
              break;
            }
            ImageMsg out;
            out.from_utf8 = c.nick;
            out.filename_utf8 = msg->filename_utf8;
            out.bytes = std::move(msg->bytes);
            broadcast(c.fd, pack_image(out));
            std::cout << "[" << now_time_string() << "] <" << c.nick << "> sent image " << out.filename_utf8
                      << " (" << out.bytes.size() << " bytes)\n";
            break;
          }
          case MsgType::NOTICE: {
            // 客户端 NOTICE 忽略（防止伪造系统消息）
            break;
          }
          default: {
            (void)send_all(c.fd, pack_notice_utf8("未知消息类型，已忽略"));
            break;
          }
        }
      }
    }

    remove_closed();
  }

  for (auto& c : clients) close_fd(c.fd);
  close_fd(listen_fd);
  return 0;
}

}  // namespace dnet


