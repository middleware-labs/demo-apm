#include <pthread.h>

#include <chrono>
#include <csignal>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

#include <httplib.h>

#include "opentelemetry/context/propagation/global_propagator.h"
#include "opentelemetry/context/propagation/text_map_propagator.h"
#include "opentelemetry/context/runtime_context.h"
#include "opentelemetry/trace/provider.h"
#include "tracing.h"

namespace context   = opentelemetry::context;
namespace nostd     = opentelemetry::nostd;
namespace trace_api = opentelemetry::trace;

namespace
{
constexpr int kPort = 8080;

nostd::shared_ptr<trace_api::Tracer> GetTracer()
{
  return trace_api::Provider::GetTracerProvider()->GetTracer("cpp-demo");
}

// Lets the OpenTelemetry propagator read trace headers from a request.
class RequestCarrier : public context::propagation::TextMapCarrier
{
public:
  explicit RequestCarrier(const httplib::Request &request) : request_(request) {}

  nostd::string_view Get(nostd::string_view key) const noexcept override
  {
    auto header = request_.headers.find(std::string(key.data(), key.size()));
    if (header == request_.headers.end())
    {
      return "";
    }
    return header->second;
  }

  // Only needed for outgoing requests.
  void Set(nostd::string_view, nostd::string_view) noexcept override {}

private:
  const httplib::Request &request_;
};

using Handler = std::function<void(const httplib::Request &, httplib::Response &)>;

// Wraps a handler in a server span.
Handler Traced(const std::string &route, Handler handler)
{
  return [route, handler](const httplib::Request &request, httplib::Response &response) {
    RequestCarrier carrier(request);
    auto current = context::RuntimeContext::GetCurrent();

    trace_api::StartSpanOptions options;
    options.kind   = trace_api::SpanKind::kServer;
    options.parent = context::propagation::GlobalTextMapPropagator::GetGlobalPropagator()->Extract(
        carrier, current);

    auto span  = GetTracer()->StartSpan(request.method + " " + route,
                                        {{"http.request.method", request.method},
                                         {"http.route", route},
                                         {"url.path", request.path},
                                         {"url.scheme", "http"}},
                                        options);
    auto scope = GetTracer()->WithActiveSpan(span);

    response.status = 200;
    try
    {
      handler(request, response);
    }
    catch (const std::exception &error)
    {
      span->AddEvent("exception", {{"exception.type", "std::exception"},
                                   {"exception.message", error.what()}});
      span->SetStatus(trace_api::StatusCode::kError, error.what());
      response.status = 500;
      response.set_content("{\"error\":\"internal server error\"}\n", "application/json");
    }
    span->SetAttribute("http.response.status_code", response.status);
    span->End();
  };
}

// Simulates a slow lookup. The span becomes a child of the active server span.
void LoadOrder(const std::string &order_id)
{
  auto span  = GetTracer()->StartSpan("load-order", {{"order.id", order_id}});
  auto scope = GetTracer()->WithActiveSpan(span);
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  span->End();
}

void CalculateTotal(const std::string &order_id)
{
  auto span  = GetTracer()->StartSpan("calculate-total", {{"order.id", order_id}});
  auto scope = GetTracer()->WithActiveSpan(span);
  std::this_thread::sleep_for(std::chrono::milliseconds(10));
  span->SetAttribute("order.items", 3);
  span->End();
}
}  // namespace

int main()
{
  // Block the stop signals before any thread starts, so only the waiting thread
  // below receives them and the last spans are flushed on Ctrl+C or docker stop.
  sigset_t stop_signals;
  sigemptyset(&stop_signals);
  sigaddset(&stop_signals, SIGINT);
  sigaddset(&stop_signals, SIGTERM);
  pthread_sigmask(SIG_BLOCK, &stop_signals, nullptr);

  InitTracer();

  httplib::Server server;

  server.Get("/", Traced("/", [](const httplib::Request &, httplib::Response &response) {
    response.set_content("Hello from the C++ demo\n", "text/plain");
  }));

  server.Get(R"(/orders/(\d+))",
             Traced("/orders/{id}", [](const httplib::Request &request, httplib::Response &response) {
               const std::string order_id = request.matches[1];
               LoadOrder(order_id);
               CalculateTotal(order_id);
               response.set_content("{\"id\":" + order_id + ",\"items\":3}\n", "application/json");
             }));

  server.Get("/error", Traced("/error", [](const httplib::Request &, httplib::Response &) {
    throw std::runtime_error("demo failure");
  }));

  if (!server.bind_to_port("0.0.0.0", kPort))
  {
    std::cerr << "Could not listen on port " << kPort << std::endl;
    CleanupTracer();
    return 1;
  }

  std::thread([&server, stop_signals]() {
    int signal = 0;
    sigwait(&stop_signals, &signal);
    server.wait_until_ready();
    server.stop();
  }).detach();

  std::cout << "Listening on http://localhost:" << kPort << std::endl;
  const bool stopped_cleanly = server.listen_after_bind();

  CleanupTracer();
  return stopped_cleanly ? 0 : 1;
}
