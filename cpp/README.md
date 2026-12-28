# C++ demo

A small HTTP service instrumented with the upstream [opentelemetry-cpp](https://github.com/open-telemetry/opentelemetry-cpp) SDK. It sends traces straight to Middleware over OTLP/HTTP, so the Middleware Agent is not required.

| Endpoint | What it shows |
|---|---|
| `GET /` | A single server span |
| `GET /orders/{id}` | A server span with two child spans |
| `GET /error` | A span with an error status and an exception event (returns HTTP 500) |

The service also continues traces from callers that send a W3C `traceparent` header.

You need your Middleware UID (from `https://<uid>.middleware.io`) and API key.

## Run with Docker

```bash
cd cpp-demo
cp .env.example .env   # then set MW_UID and MW_API_KEY
docker compose up --build
```

The first build compiles the OpenTelemetry SDK, so it takes several minutes. Later builds reuse that layer. If the build runs out of memory, lower the number of parallel jobs with `docker compose build --build-arg BUILD_JOBS=1`.

## Run without Docker

These steps are for Debian and Ubuntu.

1. Install the build dependencies:

   ```bash
   sudo apt-get update
   sudo apt-get install -y build-essential cmake git libprotobuf-dev protobuf-compiler libabsl-dev libcurl4-openssl-dev
   ```

2. Build and install the SDK, outside this repository:

   ```bash
   git clone --depth 1 --branch v1.28.0 https://github.com/open-telemetry/opentelemetry-cpp.git
   cd opentelemetry-cpp
   cmake -B build -DCMAKE_BUILD_TYPE=Release -DWITH_OTLP_HTTP=ON -DBUILD_TESTING=OFF -DWITH_BENCHMARK=OFF
   cmake --build build --parallel 4
   sudo cmake --install build --prefix /usr/local
   ```

3. From the `cpp/cpp-demo` folder of this repository, set the environment variables, then build and run the demo:

   ```bash
   export OTEL_EXPORTER_OTLP_ENDPOINT="https://<uid>.middleware.io:443"
   export OTEL_EXPORTER_OTLP_PROTOCOL="http/protobuf"
   export OTEL_EXPORTER_OTLP_HEADERS="authorization=<MW_API_KEY>"
   export OTEL_SERVICE_NAME="cpp-demo"
   export OTEL_RESOURCE_ATTRIBUTES="service.version=1.0.0,deployment.environment=demo"

   cmake -B build
   cmake --build build
   ./build/cpp-demo
   ```

## Send some traffic

```bash
curl http://localhost:8080/
curl http://localhost:8080/orders/42
curl http://localhost:8080/error
```

Then open **APM → Services** in Middleware and look for `cpp-demo`. New data can take a few minutes to appear.

If nothing shows up, check the service's output: failed exports are logged there with the HTTP status.

## Learn more

[C++ setup in the Middleware docs](https://docs.middleware.io/get-started/apm/cpp)
