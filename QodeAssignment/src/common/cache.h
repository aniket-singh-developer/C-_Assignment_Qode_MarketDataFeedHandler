#pragma once

#include "protocol.h"
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

struct MarketState {
  double best_bid;
  double best_ask;
  uint32_t bid_quantity;
  uint32_t ask_quantity;
  double last_traded_price;
  uint32_t last_traded_quantity;
  uint64_t last_update_time;
  uint64_t update_count;
};

// Internal representation for atomic access using SeqLock
struct AtomicMarketState {
  std::atomic<uint64_t> seq_lock{0}; // Even = consistent, Odd = updating

  // We store data in plain structs, but access is guarded
  double best_bid;
  double best_ask;
  uint32_t bid_quantity;
  uint32_t ask_quantity;
  double last_traded_price;
  uint32_t last_traded_quantity;
  uint64_t last_update_time;
  uint64_t update_count;

  AtomicMarketState()
      : seq_lock(0), best_bid(0), best_ask(0), bid_quantity(0), ask_quantity(0),
        last_traded_price(0), last_traded_quantity(0), last_update_time(0),
        update_count(0) {}
};

class SymbolCache {
public:
  SymbolCache(size_t num_symbols = 100) {
    states_.reserve(num_symbols);
    for (size_t i = 0; i < num_symbols; ++i) {
      states_.push_back(std::make_unique<AtomicMarketState>());
    }
  }

  void updateQuote(uint16_t symbol_id, const QuotePayload &quote,
                   uint64_t timestamp) {
    if (symbol_id >= states_.size())
      return;
    auto &s = *states_[symbol_id];

    uint64_t seq = s.seq_lock.load(std::memory_order_relaxed);
    s.seq_lock.store(seq + 1, std::memory_order_release); // Make odd

    s.best_bid = quote.bid_price;
    s.best_ask = quote.ask_price;
    s.bid_quantity = quote.bid_quantity;
    s.ask_quantity = quote.ask_quantity;
    s.last_update_time = timestamp;
    s.update_count++;

    s.seq_lock.store(seq + 2, std::memory_order_release); // Make even
  }

  void updateTrade(uint16_t symbol_id, const TradePayload &trade,
                   uint64_t timestamp) {
    if (symbol_id >= states_.size())
      return;
    auto &s = *states_[symbol_id];

    uint64_t seq = s.seq_lock.load(std::memory_order_relaxed);
    s.seq_lock.store(seq + 1, std::memory_order_release); // Make odd

    s.last_traded_price = trade.price;
    s.last_traded_quantity = trade.quantity;
    s.last_update_time = timestamp;
    s.update_count++;

    s.seq_lock.store(seq + 2, std::memory_order_release); // Make even
  }

  // Reader
  MarketState getSnapshot(uint16_t symbol_id) const {
    MarketState snapshot;
    if (symbol_id >= states_.size())
      return snapshot;
    const auto &s = *states_[symbol_id];

    uint64_t seq0, seq1;
    do {
      seq0 = s.seq_lock.load(std::memory_order_acquire);
      // If odd, writer is active, spin/wait
      if (seq0 & 1) {
        // simple yield or continue
        continue;
      }

      snapshot.best_bid = s.best_bid;
      snapshot.best_ask = s.best_ask;
      snapshot.bid_quantity = s.bid_quantity;
      snapshot.ask_quantity = s.ask_quantity;
      snapshot.last_traded_price = s.last_traded_price;
      snapshot.last_traded_quantity = s.last_traded_quantity;
      snapshot.last_update_time = s.last_update_time;
      snapshot.update_count = s.update_count;

      std::atomic_thread_fence(std::memory_order_acquire);
      seq1 = s.seq_lock.load(std::memory_order_acquire);
    } while (seq0 != seq1 || (seq0 & 1));

    return snapshot;
  }

  // For visualization to know how many symbols
  size_t size() const { return states_.size(); }

private:
  // Use unique_ptr to hold non-copyable atomic structs
  std::vector<std::unique_ptr<AtomicMarketState>> states_;
};
