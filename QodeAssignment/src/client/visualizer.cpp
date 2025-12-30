#include "visualizer.h"
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>

Visualizer::Visualizer(SymbolCache &cache, LatencyTracker &tracker,
                       Parser &parser)
    : cache_(cache), tracker_(tracker), parser_(parser) {}

void Visualizer::clear_screen() { std::cout << "\033[2J"; }

void Visualizer::move_cursor_home() { std::cout << "\033[H"; }

std::string Visualizer::format_number(double num) {
  std::stringstream ss;
  ss << std::fixed << std::setprecision(2) << num;
  return ss.str();
}

void Visualizer::render() {
  // Gather data
  struct SymbolView {
    uint16_t id;
    MarketState state;
  };

  std::vector<SymbolView> active_symbols;
  size_t total_symbols = cache_.size();

  for (size_t i = 0; i < total_symbols; ++i) {
    MarketState s = cache_.getSnapshot(static_cast<uint16_t>(i));
    if (s.update_count > 0) {
      active_symbols.push_back({static_cast<uint16_t>(i), s});
    }
  }

  // Sort by update count
  std::sort(active_symbols.begin(), active_symbols.end(),
            [](const SymbolView &a, const SymbolView &b) {
              return a.state.update_count > b.state.update_count;
            });

  // Take top 20
  size_t display_count = std::min(active_symbols.size(), size_t(20));

  // Statistics
  LatencyStats stats = tracker_.get_stats();

  // Buffer output to string to avoid flicker
  std::stringstream ss;
  ss << "\033[H"; // Move home

  ss << "=== NSE Market Data Feed Handler ===\n";
  ss << "Connected to: localhost:9876\n";
  ss << "Total Messages: " << parser_.get_messages_processed()
     << " | Sequence Gaps: " << parser_.get_sequence_gaps() << "\n";
  ss << "Latency (ns): p50=" << stats.p50 << " p99=" << stats.p99
     << " p99.9=" << stats.p999 << "\n\n";

  ss << std::left << std::setw(8) << "Symbol" << std::right << std::setw(10)
     << "Bid" << std::setw(8) << "BQty" << std::setw(10) << "Ask"
     << std::setw(8) << "AQty" << std::setw(10) << "LTP" << std::setw(10)
     << "LTQ" << std::setw(10) << "Updates" << "\n";

  ss << std::string(74, '-') << "\n";

  for (size_t i = 0; i < display_count; ++i) {
    const auto &sym = active_symbols[i];
    ss << std::left << std::setw(8) << ("SYM" + std::to_string(sym.id));

    // Colors?
    // Basic display first
    ss << std::right << std::setw(10) << std::fixed << std::setprecision(2)
       << sym.state.best_bid;
    ss << std::setw(8) << sym.state.bid_quantity;
    ss << std::setw(10) << std::fixed << std::setprecision(2)
       << sym.state.best_ask;
    ss << std::setw(8) << sym.state.ask_quantity;
    ss << std::setw(10) << std::fixed << std::setprecision(2)
       << sym.state.last_traded_price;
    ss << std::setw(10) << sym.state.last_traded_quantity;
    ss << std::setw(10) << sym.state.update_count;
    ss << "\n";
  }

  // Clear rest of screen if list shrunk?
  // \033[J clears from cursor to end of screen.
  ss << "\033[J";

  std::cout << ss.str() << std::flush;
}
