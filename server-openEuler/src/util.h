#pragma once

#include <cstdint>
#include <string>

namespace dnet {

struct HostPort {
  std::string host;
  uint16_t port = 0;
};

// Parse argv like: --host 0.0.0.0 --port 9000
HostPort parse_args_or_default(int argc, char** argv, HostPort def = {"0.0.0.0", 9000});

std::string now_time_string();

}  // namespace dnet


