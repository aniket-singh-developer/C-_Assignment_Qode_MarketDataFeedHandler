#pragma once

#include "../common/cache.h"
#include "../common/latency_tracker.h"
#include "parser.h"
#include <atomic>
#include <string>

class Visualizer {
public:
  Visualizer(SymbolCache &cache, LatencyTracker &tracker, Parser &parser);

  void update();
  void render();

private:
  SymbolCache &cache_;
  LatencyTracker &tracker_;
  Parser &parser_;

  void clear_screen();
  void move_cursor_home();
  std::string format_number(double num);
};
