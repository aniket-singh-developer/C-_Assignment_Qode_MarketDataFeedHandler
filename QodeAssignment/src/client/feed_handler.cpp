#include "../common/cache.h"
#include "../common/epoll_shim.h"
#include "../common/latency_tracker.h"
#include "parser.h"
#include "socket.h"
#include "visualizer.h"
#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>
#include <vector>

std::atomic<bool> g_running(true);

int main() {
  // 1. Initialize Components
  SymbolCache cache(100);
  LatencyTracker tracker;
  Parser parser(cache, tracker);
  Visualizer visualizer(cache, tracker, parser);
  MarketDataSocket socket;

  // 2. Connect to Server
  std::cout << "Connecting to server..." << std::endl;
  // Simple retry loop
  while (g_running) {
    if (socket.connect("127.0.0.1", 9876)) {
      std::cout << "Connected!" << std::endl;
      break;
    }
    std::cout << "Connection failed, retrying in 1s..." << std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(1));
  }

  if (!g_running)
    return 0;

  // 3. Subscribe
  std::vector<uint16_t> subs;
  for (uint16_t i = 0; i < 100; ++i)
    subs.push_back(i);
  socket.send_subscription(subs);

  // 4. Setup Epoll
  int epoll_fd = epoll_create1(0);
  epoll_event ev;
  ev.events = EPOLLIN | EPOLLET;
  ev.data.fd = socket.get_fd();
  epoll_ctl(epoll_fd, EPOLL_CTL_ADD, socket.get_fd(), &ev);

  // 5a. Input Handling Thread
  std::thread input_thread([&]() {
    char c;
    while (g_running && std::cin >> c) {
      if (c == 'q') {
        g_running = false;
        break;
      }
    }
  });

  // 5. Visualization Thread
  std::thread vis_thread([&]() {
    while (g_running) {
      visualizer.render();
      std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
  });

  // 6. Main Network Loop
  const size_t RECV_BUF_SIZE = 65536; // 64KB chunks
  uint8_t buffer[RECV_BUF_SIZE];

  // Stream buffer handling
  std::vector<uint8_t> stream_buffer;
  stream_buffer.reserve(4 * 1024 * 1024); // 4MB

  epoll_event events[10];

  while (g_running) {
    int n = epoll_wait(epoll_fd, events, 10, 100);

    for (int i = 0; i < n; ++i) {
      if (events[i].data.fd == socket.get_fd()) {
        // Read until EAGAIN
        while (true) {
          ssize_t bytes_read = socket.receive(buffer, RECV_BUF_SIZE);
          if (bytes_read > 0) {
            // Append to stream buffer
            size_t old_size = stream_buffer.size();
            stream_buffer.resize(old_size + bytes_read);
            memcpy(stream_buffer.data() + old_size, buffer, bytes_read);

            // Parse
            size_t processed =
                parser.parse(stream_buffer.data(), stream_buffer.size());

            // Remove processed data
            if (processed > 0) {
              if (processed == stream_buffer.size()) {
                stream_buffer.clear();
              } else {
                stream_buffer.erase(stream_buffer.begin(),
                                    stream_buffer.begin() + processed);
              }
            }
          } else if (bytes_read == 0) {
            // Disconnected
            // std::cerr << "Server disconnected!" << std::endl;
            // Visualizer might be overwriting stderr.
            socket.disconnect();

            // Reconnect
            epoll_ctl(epoll_fd, EPOLL_CTL_DEL, socket.get_fd(), nullptr);

            while (g_running && !socket.connect("127.0.0.1", 9876)) {
              std::this_thread::sleep_for(std::chrono::seconds(1));
            }

            if (g_running) {
              socket.send_subscription(subs);
              ev.data.fd = socket.get_fd();
              epoll_ctl(epoll_fd, EPOLL_CTL_ADD, socket.get_fd(), &ev);
            }
            break;
          } else {
            // Error w/ EAGAIN
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
              break;
            } else {
              // Fatal error?
              // For robust client, maybe also reconnect.
              break;
            }
          }
        }
      }
    }
  }

  g_running = false;
  if (vis_thread.joinable())
    vis_thread.join();
  if (input_thread.joinable())
    input_thread.detach(); // Detach since cin is blocking
  close(epoll_fd);

  return 0;
}
