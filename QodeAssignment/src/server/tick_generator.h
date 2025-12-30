#pragma once

#include "../common/protocol.h"
#include <cstdint>
#include <random>
#include <vector>

struct SymbolProperties {
  uint16_t id;
  double price;
  double volatility; // Sigma
  double drift;      // Mu
};

class TickGenerator {
public:
  TickGenerator(size_t num_symbols = 100);

  // Generate a new tick for a specific symbol
  // Returns true if a tick was generated, false otherwise
  // The outputs are filled into the reference arguments
  bool generate(uint16_t symbol_id, double dt, uint8_t &out_type,
                TradePayload &out_trade, QuotePayload &out_quote);

  const std::vector<SymbolProperties> &get_symbols() const { return symbols_; }

private:
  std::vector<SymbolProperties> symbols_;
  std::mt19937 rng_;
  std::normal_distribution<double> normal_dist_;
  std::uniform_real_distribution<double> uniform_dist_;
};
