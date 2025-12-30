#pragma once

#include <atomic>
#include <map>
#include <mutex>
#include <netinet/in.h>
#include <string>
#include <thread>
#include <vector>

#include "tick_generator.h"

class ExchangeSimulator {
public:
  ExchangeSimulator(uint16_t port, size_t num_symbols = 100);
  ~ExchangeSimulator();

  void start();
  void stop();

  // Sets tick rate (ticks per second total across all symbols)
  void set_tick_rate(uint32_t ticks_per_second);

private:
  void run_accept_loop();
  void run_tick_loop();

  void set_non_blocking(int fd);
  void handle_new_connection(int server_fd);
  void handle_client_disconnect(int client_fd);
  void broadcast(const void *data, size_t len);

  uint16_t port_;
  int server_fd_;
  int epoll_fd_;

  std::atomic<bool> running_;
  std::atomic<uint32_t> ticks_per_second_;

  TickGenerator tick_gen_;

  std::thread accept_thread_;
  std::thread tick_thread_;

  // Connected clients
  std::mutex clients_mutex_;
  std::vector<int> client_fds_;

  uint32_t seq_num_;
};
