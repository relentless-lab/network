#include "util.h"

#include <chrono>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace dnet {

static bool is_flag(const char* s, const char* flag) { return std::strcmp(s, flag) == 0; }

HostPort parse_args_or_default(int argc, char** argv, HostPort def) {
  HostPort out = def;
  for (int i = 1; i < argc; i++) {
    if (is_flag(argv[i], "--host") && i + 1 < argc) {
      out.host = argv[++i];
      continue;
    }
    if (is_flag(argv[i], "--port") && i + 1 < argc) {
      out.port = static_cast<uint16_t>(std::stoi(argv[++i]));
      continue;
    }
    if (is_flag(argv[i], "--help") || is_flag(argv[i], "-h")) {
      std::cout << "Usage: dnet_server [--host 0.0.0.0] [--port 9000]\n";
      std::exit(0);
    }
  }
  return out;
}

std::string now_time_string() {
  using namespace std::chrono;
  auto now = system_clock::now();
  auto t = system_clock::to_time_t(now);
  std::tm tm{};
  localtime_r(&t, &tm);

  std::ostringstream oss;
  oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
  return oss.str();
}

}  // namespace dnet


