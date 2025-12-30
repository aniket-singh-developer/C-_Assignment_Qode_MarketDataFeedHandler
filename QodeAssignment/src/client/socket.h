#pragma once

#include <cstdint>
#include <string>
#include <unistd.h>
#include <vector>

class MarketDataSocket {
public:
  MarketDataSocket();
  ~MarketDataSocket();

  bool connect(const std::string &host, uint16_t port);
  void disconnect();
  bool is_connected() const;

  ssize_t receive(void *buffer, size_t max_len);
  bool send_subscription(const std::vector<uint16_t> &symbol_ids);

  // Get internal file descriptor
  int get_fd() const { return sock_fd_; }

private:
  int sock_fd_;
  bool connected_;
};
