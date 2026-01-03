cmake_minimum_required(VERSION 3.16)
project(dnet_server LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(dnet_server
  src/main.cpp
  src/server.cpp
  src/protocol.cpp
  src/util.cpp
)

target_include_directories(dnet_server PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(dnet_server PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(dnet_server PRIVATE pthread)


