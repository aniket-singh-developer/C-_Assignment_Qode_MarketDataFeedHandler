#include "exchange_simulator.h"
#include "../common/epoll_shim.h"
#include <arpa/inet.h>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <sys/socket.h>
#include <unistd.h>

ExchangeSimulator::ExchangeSimulator(uint16_t port, size_t num_symbols)
    : port_(port), running_(false), ticks_per_second_(10000),
      tick_gen_(num_symbols), seq_num_(0) {}

ExchangeSimulator::~ExchangeSimulator() { stop(); }

void ExchangeSimulator::start() {
  if (running_)
    return;

  // Create Socket
  server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd_ < 0) {
    perror("Socket creation failed");
    return;
  }

  int opt = 1;
  setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  set_non_blocking(server_fd_);

  sockaddr_in addr;
  std::memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = INADDR_ANY;
  addr.sin_port = htons(port_);

  if (bind(server_fd_, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    perror("Bind failed");
    return;
  }

  if (listen(server_fd_, SOMAXCONN) < 0) {
    perror("Listen failed");
    return;
  }

  // Create Epoll
  epoll_fd_ = epoll_create1(0);
  if (epoll_fd_ < 0) {
    perror("Epoll create failed");
    return;
  }

  epoll_event ev;
  ev.events = EPOLLIN | EPOLLET;
  ev.data.fd = server_fd_;
  if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, server_fd_, &ev) < 0) {
    perror("Epoll ctl failed");
    return;
  }

  running_ = true;
  accept_thread_ = std::thread(&ExchangeSimulator::run_accept_loop, this);
  tick_thread_ = std::thread(&ExchangeSimulator::run_tick_loop, this);

  std::cout << "Exchange Simulator started on port " << port_ << std::endl;
}

void ExchangeSimulator::stop() {
  running_ = false;
  if (accept_thread_.joinable())
    accept_thread_.join();
  if (tick_thread_.joinable())
    tick_thread_.join();

  close(server_fd_);
  close(epoll_fd_);
  // Close clients
  std::lock_guard<std::mutex> lock(clients_mutex_);
  for (int fd : client_fds_)
    close(fd);
  client_fds_.clear();
}

void ExchangeSimulator::set_tick_rate(uint32_t ticks_per_second) {
  ticks_per_second_ = ticks_per_second;
}

void ExchangeSimulator::set_non_blocking(int fd) {
  int flags = fcntl(fd, F_GETFL, 0);
  fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

void ExchangeSimulator::run_accept_loop() {
  const int MAX_EVENTS = 64;
  epoll_event events[MAX_EVENTS];

  while (running_) {
    int n = epoll_wait(epoll_fd_, events, MAX_EVENTS, 100);
    for (int i = 0; i < n; ++i) {
      if (events[i].data.fd == server_fd_) {
        handle_new_connection(server_fd_);
      } else {
        // Check if client disconnected or sent data (subscription)
        // For now, we only handle disconnects on error/close
        // We should read input if any, but simulator mainly sends.
        // If specific client handling needed, do it here.
        // Simple version: if error or HUP, close.
        if (events[i].events & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) {
          handle_client_disconnect(events[i].data.fd);
        }
      }
    }
  }
}

void ExchangeSimulator::handle_new_connection(int server_fd) {
  while (true) {
    sockaddr_in client_addr;
    socklen_t len = sizeof(client_addr);
    int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &len);
    if (client_fd < 0) {
      if (errno == EAGAIN || errno == EWOULDBLOCK)
        break;
      else {
        perror("Accept failed");
        break;
      }
    }

    set_non_blocking(client_fd);

    epoll_event ev;
    ev.events = EPOLLIN | EPOLLET | EPOLLRDHUP;
    ev.data.fd = client_fd;
    epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, client_fd, &ev);

    std::lock_guard<std::mutex> lock(clients_mutex_);
    client_fds_.push_back(client_fd);
    std::cout << "New client connected: " << client_fd << std::endl;
  }
}

void ExchangeSimulator::handle_client_disconnect(int client_fd) {
  std::cout << "Client disconnected: " << client_fd << std::endl;
  epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, client_fd, nullptr);
  close(client_fd);

  std::lock_guard<std::mutex> lock(clients_mutex_);
  auto it = std::remove(client_fds_.begin(), client_fds_.end(), client_fd);
  client_fds_.erase(it, client_fds_.end());
}

void ExchangeSimulator::run_tick_loop() {
  uint8_t buffer[MAX_MSG_SIZE];
  uint16_t num_symbols = tick_gen_.get_symbols().size();

  // Nanoseconds per tick based on rate
  // If 100k ticks/sec -> 10us per tick

  while (running_) {
    uint32_t tps = ticks_per_second_.load();
    if (tps == 0) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
      continue;
    }

    uint64_t ns_per_tick = 1000000000ULL / tps;
    auto next_tick_time = std::chrono::steady_clock::now();

    // Burst loop? Or just simple sleep.
    // For 100k+ msg/sec, sleep is tricky. Spinning might be needed for high
    // precision. Or batching. Let's generate a batch or just loop continuously
    // if falling behind.

    // Pick a random symbol
    static std::mt19937 gen(std::random_device{}());
    std::uniform_int_distribution<> dis(0, num_symbols - 1);

    uint16_t sym_id = dis(gen);

    uint8_t type;
    TradePayload trade;
    QuotePayload quote;

    // 1ms time step for physics
    if (tick_gen_.generate(sym_id, 0.001, type, trade, quote)) {
      // Build Message
      MessageHeader *header = (MessageHeader *)buffer;
      header->msg_type = type;
      header->seq_num = ++seq_num_;

      struct timespec ts;
      clock_gettime(CLOCK_REALTIME, &ts);
      header->timestamp = (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec;

      header->symbol_id = sym_id;

      size_t payload_len = 0;
      if (type == MSG_TYPE_TRADE) {
        memcpy(buffer + sizeof(MessageHeader), &trade, sizeof(TradePayload));
        payload_len = sizeof(TradePayload);
      } else {
        memcpy(buffer + sizeof(MessageHeader), &quote, sizeof(QuotePayload));
        payload_len = sizeof(QuotePayload);
      }

      // Checksum
      size_t total_len = sizeof(MessageHeader) + payload_len;
      // Append checksum (4 bytes)
      // We need to write it at buffer + total_len
      // But first calculate it on the current data

      // Wait, the requirement says "last 4 bytes of message".
      // So the message struct effectively has a tail.
      // Let's assume we append 4 bytes.

      uint32_t chk = calculate_checksum32(buffer, total_len);
      // But wait, the checksum validation is "last 4 bytes ... XOR of all
      // PREVIOUS bytes". So we define the message as data + checksum. We put
      // data, then calculate checksum of data, then append.

      memcpy(buffer + total_len, &chk, sizeof(uint32_t));
      total_len += sizeof(uint32_t);

      broadcast(buffer, total_len);
    }

    // Wait for next tick slot
    next_tick_time += std::chrono::nanoseconds(ns_per_tick);
    std::this_thread::sleep_until(next_tick_time);
  }
}

void ExchangeSimulator::broadcast(const void *data, size_t len) {
  std::lock_guard<std::mutex> lock(clients_mutex_);
  for (int fd : client_fds_) {
    // Simple send, ignore errors/blocking for now (as per "basic" flow control)
    // In real world, use a ring buffer per client.
    send(fd, data, len, MSG_NOSIGNAL);
  }
}

// Main entry point for server
int main(int argc, char **argv) {
  ExchangeSimulator server(MARKET_DATA_PORT);
  server.start();

  // Wait for user input
  std::string cmd;
  while (true) {
    if (std::cin >> cmd && cmd == "q") {
      break;
    }
    if (std::cin.eof()) {
      // EOF reached (e.g. background mode), sleep to keep server alive
      std::cin.clear();
      std::this_thread::sleep_for(std::chrono::seconds(1));
    }
  }

  server.stop();
  return 0;
}
