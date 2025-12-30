#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

struct LatencyStats {
  uint64_t min;
  uint64_t max;
  uint64_t mean;
  uint64_t p50;
  uint64_t p95;
  uint64_t p99;
  uint64_t p999;
  uint64_t sample_count;
};

class LatencyTracker {
public:
  LatencyTracker(size_t max_samples = 1000000)
      : buffer_size_(max_samples), head_(0) {
    samples_.resize(max_samples);
  }

  void record(uint64_t latency_ns) {
    size_t idx = head_.fetch_add(1, std::memory_order_relaxed);
    if (idx < buffer_size_) {
      samples_[idx] = latency_ns;
    }
  }

  LatencyStats get_stats() const {
    LatencyStats stats = {0, 0, 0, 0, 0, 0, 0, 0};
    size_t count = std::min(static_cast<size_t>(head_), buffer_size_);

    if (count == 0)
      return stats;

    // Copy samples to sort
    std::vector<uint64_t> sorted_samples;
    sorted_samples.reserve(count);
    for (size_t i = 0; i < count; ++i) {
      sorted_samples.push_back(samples_[i]);
    }
    std::sort(sorted_samples.begin(), sorted_samples.end());

    stats.min = sorted_samples.front();
    stats.max = sorted_samples.back();
    stats.sample_count = count;

    uint64_t sum = 0;
    for (uint64_t val : sorted_samples)
      sum += val;
    stats.mean = sum / count;

    stats.p50 = sorted_samples[static_cast<size_t>(count * 0.50)];
    stats.p95 = sorted_samples[static_cast<size_t>(count * 0.95)];
    stats.p99 = sorted_samples[static_cast<size_t>(count * 0.99)];
    stats.p999 = sorted_samples[static_cast<size_t>(count * 0.999)];

    return stats;
  }

  void export_csv(const std::string &filename) const {
    std::ofstream file(filename);
    file << "latency_ns\n";
    size_t count = std::min(static_cast<size_t>(head_), buffer_size_);
    for (size_t i = 0; i < count; ++i) {
      file << samples_[i] << "\n";
    }
    file.close();
  }

private:
  std::vector<uint64_t> samples_;
  size_t buffer_size_;
  std::atomic<size_t> head_;
};
