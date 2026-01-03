#include "util.h"

#include <cstdint>
#include <iostream>

namespace dnet {
int run_server(const std::string& host, uint16_t port);
}

int main(int argc, char** argv) {
  dnet::HostPort hp = dnet::parse_args_or_default(argc, argv, {"0.0.0.0", 9000});
  std::cout << "dnet_server starting...\n";
  return dnet::run_server(hp.host, hp.port);
}


