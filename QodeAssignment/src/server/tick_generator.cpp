#include "tick_generator.h"
#include <cmath>
#include <iostream>

TickGenerator::TickGenerator(size_t num_symbols)
    : normal_dist_(0.0, 1.0), uniform_dist_(0.0, 1.0) {
  std::random_device rd;
  rng_.seed(rd());

  symbols_.reserve(num_symbols);
  for (size_t i = 0; i < num_symbols; ++i) {
    SymbolProperties prop;
    prop.id = static_cast<uint16_t>(i);
    // Random starting price 100-5000
    prop.price = 100.0 + (uniform_dist_(rng_) * 4900.0);
    // Volatility 0.01 - 0.06
    prop.volatility = 0.01 + (uniform_dist_(rng_) * 0.05);
    // Drift -0.05 to +0.05 (roughly)
    prop.drift = (uniform_dist_(rng_) - 0.5) * 0.1;

    symbols_.push_back(prop);
  }
}

bool TickGenerator::generate(uint16_t symbol_id, double dt, uint8_t &out_type,
                             TradePayload &out_trade, QuotePayload &out_quote) {
  if (symbol_id >= symbols_.size())
    return false;

  auto &sym = symbols_[symbol_id];

  // Geometric Brownian Motion
  // S_t+dt = S_t * exp((mu - 0.5*sigma^2)*dt + sigma*sqrt(dt)*Z)
  double epsilon = normal_dist_(rng_);
  double exponent = (sym.drift - 0.5 * sym.volatility * sym.volatility) * dt +
                    sym.volatility * std::sqrt(dt) * epsilon;

  sym.price *= std::exp(exponent);

  // Determine message type (70% Quote, 30% Trade)
  double msg_type_rand = uniform_dist_(rng_);

  if (msg_type_rand < 0.3) {
    // Trade
    out_type = MSG_TYPE_TRADE;
    out_trade.price =
        std::round(sym.price * 100.0) / 100.0; // Round to 2 decimals
    out_trade.quantity =
        1 + static_cast<uint32_t>(std::abs(normal_dist_(rng_)) * 100);
  } else {
    // Quote
    out_type = MSG_TYPE_QUOTE;
    // Spread 0.05% - 0.2%
    double spread_pct = 0.0005 + (uniform_dist_(rng_) * 0.0015);
    double spread = sym.price * spread_pct;
    double mid = sym.price;

    out_quote.bid_price = std::round((mid - spread / 2) * 100.0) / 100.0;
    out_quote.ask_price = std::round((mid + spread / 2) * 100.0) / 100.0;
    out_quote.bid_quantity =
        100 + static_cast<uint32_t>(std::abs(normal_dist_(rng_)) * 1000);
    out_quote.ask_quantity =
        100 + static_cast<uint32_t>(std::abs(normal_dist_(rng_)) * 1000);
  }
  return true;
}
