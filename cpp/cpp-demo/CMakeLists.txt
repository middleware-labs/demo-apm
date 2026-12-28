cmake_minimum_required(VERSION 3.16)
project(cpp-demo CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(opentelemetry-cpp CONFIG REQUIRED COMPONENTS api sdk exporters_otlp_http)
find_package(Threads REQUIRED)

# Header-only HTTP server used by the demo. The demo serves plain HTTP, so the
# optional TLS and compression dependencies are turned off.
include(FetchContent)
set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF)
set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF)
set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF)
FetchContent_Declare(
  httplib
  GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
  GIT_TAG        v0.18.3
  GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(httplib)

add_executable(cpp-demo main.cc tracing.cc)
target_link_libraries(cpp-demo
  PRIVATE
    httplib::httplib
    Threads::Threads
    opentelemetry-cpp::api
    opentelemetry-cpp::trace
    opentelemetry-cpp::otlp_http_exporter
)
