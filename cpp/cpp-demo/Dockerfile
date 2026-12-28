FROM ubuntu:24.04 AS build

RUN apt-get update \
  && apt-get install -y --no-install-recommends \
    build-essential ca-certificates cmake git \
    libprotobuf-dev protobuf-compiler libabsl-dev libcurl4-openssl-dev \
  && rm -rf /var/lib/apt/lists/*

# Build opentelemetry-cpp in its own layer, so app changes don't rebuild it.
ARG OTEL_CPP_VERSION=v1.28.0
ARG BUILD_JOBS=4
RUN git clone --depth 1 --branch ${OTEL_CPP_VERSION} \
    https://github.com/open-telemetry/opentelemetry-cpp.git /src/opentelemetry-cpp \
  && cd /src/opentelemetry-cpp \
  && cmake -B build -DCMAKE_BUILD_TYPE=Release -DWITH_OTLP_HTTP=ON \
    -DBUILD_TESTING=OFF -DWITH_BENCHMARK=OFF \
  && cmake --build build --parallel ${BUILD_JOBS} \
  && cmake --install build --prefix /usr/local \
  && rm -rf /src/opentelemetry-cpp

WORKDIR /app
COPY CMakeLists.txt main.cc tracing.cc tracing.h ./
RUN cmake -B build -DCMAKE_BUILD_TYPE=Release \
  && cmake --build build --parallel ${BUILD_JOBS}

FROM ubuntu:24.04

RUN apt-get update \
  && apt-get install -y --no-install-recommends \
    ca-certificates libcurl4t64 libprotobuf32t64 \
  && rm -rf /var/lib/apt/lists/*

# The SDK is linked statically, except for its generated OTLP protobuf library.
COPY --from=build /usr/local/lib/libopentelemetry_proto.so* /usr/local/lib/
COPY --from=build /app/build/cpp-demo /usr/local/bin/cpp-demo
RUN ldconfig

USER nobody
EXPOSE 8080
CMD ["cpp-demo"]
