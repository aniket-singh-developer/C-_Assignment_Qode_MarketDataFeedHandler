#include "socket.h"
#include "../common/protocol.h"
#include <arpa/inet.h>
#include <cstring>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <sys/socket.h>

MarketDataSocket::MarketDataSocket() : sock_fd_(-1), connected_(false) {}

MarketDataSocket::~MarketDataSocket() { disconnect(); }

bool MarketDataSocket::connect(const std::string &host, uint16_t port) {
  sock_fd_ = socket(AF_INET, SOCK_STREAM, 0);
  if (sock_fd_ < 0) {
    perror("Socket creation failed");
    return false;
  }

  // Set large receive buffer (4MB)
  int rcvbuf = 4 * 1024 * 1024;
  setsockopt(sock_fd_, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf));

  // Disable Nagle's algorithm
  int flag = 1;
  setsockopt(sock_fd_, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag));

  sockaddr_in server_addr;
  std::memset(&server_addr, 0, sizeof(server_addr));
  server_addr.sin_family = AF_INET;
  server_addr.sin_port = htons(port);
  if (inet_pton(AF_INET, host.c_str(), &server_addr.sin_addr) <= 0) {
    perror("Invalid address");
    return false;
  }

  if (::connect(sock_fd_, (struct sockaddr *)&server_addr,
                sizeof(server_addr)) < 0) {
    perror("Connection failed");
    close(sock_fd_);
    return false;
  }

  // Set non-blocking AFTER connect (simplifies connect logic for now)
  int flags = fcntl(sock_fd_, F_GETFL, 0);
  fcntl(sock_fd_, F_SETFL, flags | O_NONBLOCK);

  connected_ = true;
  return true;
}

void MarketDataSocket::disconnect() {
  if (sock_fd_ >= 0) {
    close(sock_fd_);
    sock_fd_ = -1;
  }
  connected_ = false;
}

bool MarketDataSocket::is_connected() const { return connected_; }

ssize_t MarketDataSocket::receive(void *buffer, size_t max_len) {
  if (!connected_)
    return -1;
  // Don't wait, return what is available
  ssize_t n = ::recv(sock_fd_, buffer, max_len, 0);
  return n;
}

bool MarketDataSocket::send_subscription(
    const std::vector<uint16_t> &symbol_ids) {
  if (!connected_)
    return false;

  // Construct subscription message
  std::vector<uint8_t> buffer;
  buffer.push_back(SUBSCRIPTION_CMD);

  uint16_t count = htons(static_cast<uint16_t>(symbol_ids.size()));
  const uint8_t *count_ptr = reinterpret_cast<const uint8_t *>(&count);
  buffer.push_back(count_ptr[0]);
  buffer.push_back(count_ptr[1]);

  for (uint16_t id : symbol_ids) {
    uint16_t net_id = htons(id);
    const uint8_t *ptr = reinterpret_cast<const uint8_t *>(&net_id);
    buffer.push_back(ptr[0]);
    buffer.push_back(ptr[1]);
  }

  ssize_t sent = ::send(sock_fd_, buffer.data(), buffer.size(), 0);
  return (sent == static_cast<ssize_t>(buffer.size()));
}
