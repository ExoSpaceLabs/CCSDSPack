// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0
//
// Diagnostic benchmark only: no protocol implementation changes.
// Measures repeated same-process C11 codec, C++ wrapper, validation and
// owning-output costs, reporting median latency and heap allocation counts.

#include <CCSDSTime.h>
#include <PusSecondaryHeaders.h>
#include <ccsdspack/c/cuc.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

#include "benchmark_measurement.h"

namespace {
volatile std::uint64_t sink = 0U;
constexpr std::size_t iterations = 200000U;

struct Sample {
  double median_ns{};
  double min_ns{};
  double allocations_per_op{};
  double bytes_per_op{};
};

template <typename Func>
Sample measure(Func &&func) {
  for (std::size_t i = 0U; i < 256U; ++i) func();
  std::array<double, 7U> ns{};
  double alloc_per_op = 0.0;
  double bytes_per_op = 0.0;
  for (std::size_t round = 0U; round < ns.size(); ++round) {
    const auto sample = measure<0U>(iterations, func);
    ns[round] = sample.ns_per_op;
    alloc_per_op += sample.allocations_per_op;
    bytes_per_op += sample.allocated_bytes_per_op;
  }
  std::sort(ns.begin(), ns.end());
  return {ns[3U], ns[0U], alloc_per_op / 7.0, bytes_per_op / 7.0};
}

template <typename Func>
void emit(const char *label, Func &&func) {
  const Sample s = measure(func);
  std::cout << label << ',' << iterations << ','
            << std::fixed << std::setprecision(3)
            << s.median_ns << ',' << s.min_ns << ','
            << s.allocations_per_op << ',' << s.bytes_per_op << '\n';
}

void require(const bool ok) {
  if (!ok) throw std::runtime_error("CUC path benchmark setup or codec failed");
}
}  // namespace

int main() {
  try {
    const ccsds_cuc_config_t ccfg{
      CCSDS_CUC_EPOCH_CCSDS_1958_TAI,
      CCSDS_CUC_PFIELD_EXPLICIT, 4U, 2U
    };
    const ccsds_cuc_time_t ctime{0x10203040U, 0x4321U};
    const ccsds::time::CucConfiguration cppcfg{
      ccsds::time::Epoch::Ccsds1958Tai,
      ccsds::time::PFieldMode::Explicit, 4U, 2U
    };
    const ccsds::time::CucTime cpptime{ctime.coarse, ctime.fine};
    std::array<std::uint8_t, 8U> bytes{};
    std::size_t written = 0U;
    require(ccsds_cuc_encode(&ctime, &ccfg, bytes.data(), bytes.size(), &written)
            == CCSDS_STATUS_OK);
    require(written == 7U);
    const std::vector<std::uint8_t> input(bytes.begin(), bytes.begin() + written);
    const auto cppEncoded = ccsds::time::serialize(cpptime, cppcfg);
    require(cppEncoded && cppEncoded.value() == input);

    std::cout << "operation,iterations,median_ns_per_op,min_ns_per_op,"
                 "allocations_per_op,allocated_bytes_per_op\n";

    emit("c_core_validate", [&] {
      require(ccsds_cuc_validate(&ccfg) == CCSDS_STATUS_OK);
      sink += ccfg.coarse_octets;
    });
    emit("c_core_size", [&] {
      sink += ccsds_cuc_encoded_size(&ccfg);
    });
    emit("c_core_encode_caller_buffer", [&] {
      std::array<std::uint8_t, 8U> output{};
      std::size_t count = 0U;
      require(ccsds_cuc_encode(&ctime, &ccfg, output.data(), output.size(), &count)
              == CCSDS_STATUS_OK && count == written);
      sink += output[count - 1U];
    });
    emit("cpp_vector_construct_only", [&] {
      std::vector<std::uint8_t> output(written);
      sink += output.back();
    });
    emit("c_core_encode_into_vector", [&] {
      std::vector<std::uint8_t> output(written);
      std::size_t count = 0U;
      require(ccsds_cuc_encode(&ctime, &ccfg, output.data(), output.size(), &count)
              == CCSDS_STATUS_OK && count == written);
      sink += output.back();
    });
    emit("cpp_bounded_encode_caller_buffer", [&] {
      std::array<std::uint8_t, 8U> output{};
      const auto count = ccsds::time::serialize(
        cpptime, cppcfg, output.data(), output.size());
      require(count && count.value() == written);
      sink += output[count.value() - 1U];
    });
    emit("cpp_wrapper_encode", [&] {
      const auto encoded = ccsds::time::serialize(cpptime, cppcfg);
      require(encoded && encoded.value().size() == written);
      sink += encoded.value().back();
    });
    emit("c_core_decode_caller_buffer", [&] {
      ccsds_cuc_time_t decoded{};
      require(ccsds_cuc_decode(bytes.data(), written, &ccfg, &decoded)
              == CCSDS_STATUS_OK);
      sink += decoded.coarse & 255U;
    });
    emit("cpp_bounded_decode_borrowed_buffer", [&] {
      const auto decoded = ccsds::time::deserialize(
        bytes.data(), written, cppcfg);
      require(decoded && decoded.value() == cpptime);
      sink += decoded.value().coarse & 255U;
    });
    const ccsds::pus::rev_a::TmTailoring aTailoring{
      1U, false, true, cppcfg, 0U
    };
    const ccsds::pus::rev_c::TmTailoring cTailoring{
      true, cppcfg, 0U
    };
    ccsds::pus::rev_a::TmHeader tmA(aTailoring);
    ccsds::pus::rev_c::TmHeader tmC(cTailoring);
    emit("cpp_pus_a_tm_set_timestamp", [&] {
      const auto updated = tmA.setTimestamp(cpptime);
      require(updated && tmA.getTimestamp() == cpptime);
      sink += tmA.getTimestamp().fine & 255U;
    });
    emit("cpp_pus_c_tm_set_timestamp", [&] {
      const auto updated = tmC.setTimestamp(cpptime);
      require(updated && tmC.getTimestamp() == cpptime);
      sink += tmC.getTimestamp().fine & 255U;
    });
    emit("cpp_wrapper_decode", [&] {
      const auto decoded = ccsds::time::deserialize(input, cppcfg);
      require(decoded && decoded.value() == cpptime);
      sink += decoded.value().coarse & 255U;
    });
    std::cout << "CCSDSPACK_CUC_PATH_PROFILE:PASS\n";
    return sink == UINT64_MAX ? 3 : 0;
  } catch (const std::exception &e) {
    std::cerr << "CUC path profile failed: " << e.what() << '\n';
    return 1;
  }
}
