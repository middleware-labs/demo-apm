#pragma once

// Sets up the global tracer provider. The exporter and resource are configured
// with the standard OTEL_* environment variables.
void InitTracer();

// Flushes pending spans and removes the global tracer provider.
void CleanupTracer();
