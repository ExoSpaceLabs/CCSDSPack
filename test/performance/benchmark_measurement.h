// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0
#ifndef CCSDSPACK_TEST_BENCHMARK_MEASUREMENT_H
#define CCSDSPACK_TEST_BENCHMARK_MEASUREMENT_H

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <new>

// Test-only allocation interception: include exactly once per benchmark
// executable's single translation unit. Not a complete heap profiler;
// matches the previous ordinary scalar/array new/delete accounting.
namespace {
std::atomic<std::size_t> g_allocations{0U};
std::atomic<std::size_t> g_allocated_bytes{0U};
thread_local bool g_track_allocations = false;

struct PerfSample {
  double ns_per_op{};
  double allocations_per_op{};
  double allocated_bytes_per_op{};
};

void recordAllocation(const std::size_t size) noexcept {
  if (!g_track_allocations) return;
  g_allocations.fetch_add(1U, std::memory_order_relaxed);
  g_allocated_bytes.fetch_add(size, std::memory_order_relaxed);
}

template <std::size_t Warmup, typename F>
PerfSample measure(const std::size_t iterations, F &&operation) {
  for (std::size_t i = 0U; i < Warmup; ++i) operation();

  g_allocations.store(0U, std::memory_order_relaxed);
  g_allocated_bytes.store(0U, std::memory_order_relaxed);

  g_track_allocations = true;
  const auto start = std::chrono::steady_clock::now();
  for (std::size_t i = 0U; i < iterations; ++i) operation();
  const auto end = std::chrono::steady_clock::now();
  g_track_allocations = false;

  const auto elapsed =
    std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

  return {
    static_cast<double>(elapsed) / static_cast<double>(iterations),
    static_cast<double>(g_allocations.load(std::memory_order_relaxed))
      / static_cast<double>(iterations),
    static_cast<double>(g_allocated_bytes.load(std::memory_order_relaxed))
      / static_cast<double>(iterations)
  };
}
} // namespace

void *operator new(const std::size_t size) {
  recordAllocation(size);
  if (void *ptr = std::malloc(size)) return ptr;
  throw std::bad_alloc{};
}
void *operator new[](const std::size_t size) {
  recordAllocation(size);
  if (void *ptr = std::malloc(size)) return ptr;
  throw std::bad_alloc{};
}
void operator delete(void *ptr) noexcept { std::free(ptr); }
void operator delete[](void *ptr) noexcept { std::free(ptr); }
void operator delete(void *ptr, std::size_t) noexcept { std::free(ptr); }
void operator delete[](void *ptr, std::size_t) noexcept { std::free(ptr); }

#endif
