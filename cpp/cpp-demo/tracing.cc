#include "tracing.h"

#include <memory>
#include <utility>

#include "opentelemetry/context/propagation/global_propagator.h"
#include "opentelemetry/exporters/otlp/otlp_http_exporter_factory.h"
#include "opentelemetry/exporters/otlp/otlp_http_exporter_options.h"
#include "opentelemetry/nostd/shared_ptr.h"
#include "opentelemetry/sdk/resource/resource.h"
#include "opentelemetry/sdk/trace/batch_span_processor_factory.h"
#include "opentelemetry/sdk/trace/batch_span_processor_options.h"
#include "opentelemetry/sdk/trace/provider.h"
#include "opentelemetry/sdk/trace/tracer_provider.h"
#include "opentelemetry/sdk/trace/tracer_provider_factory.h"
#include "opentelemetry/trace/propagation/http_trace_context.h"
#include "opentelemetry/trace/provider.h"

namespace otlp        = opentelemetry::exporter::otlp;
namespace propagation = opentelemetry::context::propagation;
namespace resource    = opentelemetry::sdk::resource;
namespace trace_api   = opentelemetry::trace;
namespace trace_sdk   = opentelemetry::sdk::trace;

namespace
{
std::shared_ptr<trace_sdk::TracerProvider> tracer_provider;
}

void InitTracer()
{
  otlp::OtlpHttpExporterOptions exporter_options;
  auto exporter = otlp::OtlpHttpExporterFactory::Create(exporter_options);

  trace_sdk::BatchSpanProcessorOptions processor_options;
  auto processor =
      trace_sdk::BatchSpanProcessorFactory::Create(std::move(exporter), processor_options);

  tracer_provider =
      trace_sdk::TracerProviderFactory::Create(std::move(processor), resource::Resource::Create({}));

  std::shared_ptr<trace_api::TracerProvider> api_provider = tracer_provider;
  trace_sdk::Provider::SetTracerProvider(api_provider);

  // Continue traces started by callers that send a W3C traceparent header.
  propagation::GlobalTextMapPropagator::SetGlobalPropagator(
      opentelemetry::nostd::shared_ptr<propagation::TextMapPropagator>(
          new trace_api::propagation::HttpTraceContext()));
}

void CleanupTracer()
{
  if (tracer_provider)
  {
    tracer_provider->ForceFlush();
  }
  tracer_provider.reset();
  std::shared_ptr<trace_api::TracerProvider> none;
  trace_sdk::Provider::SetTracerProvider(none);
}
