#pragma once

#include "../common/protocol.h"
#include <cstddef>
#include <cstdint>

// Forward declaration
class SymbolCache;
class LatencyTracker;

class Parser {
public:
  Parser(SymbolCache &cache, LatencyTracker &tracker);

  // Returns number of bytes processed
  size_t parse(const uint8_t *buffer, size_t len);

  uint32_t get_messages_processed() const { return messages_processed_; }
  uint32_t get_sequence_gaps() const { return sequence_gaps_; }

private:
  SymbolCache &cache_;
  LatencyTracker &tracker_;

  uint32_t last_seq_num_;
  uint32_t messages_processed_;
  uint32_t sequence_gaps_;
};
