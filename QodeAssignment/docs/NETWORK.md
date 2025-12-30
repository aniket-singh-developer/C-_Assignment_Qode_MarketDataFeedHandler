# Network Implementation Details

## 1. Server-Side Design
### a. Multi-client epoll handling
The server uses `epoll` in Edge-Triggered (`EPOLLET`) mode to handle multiple concurrent client connections efficiently. A single thread manages the `epoll_wait` loop, accepting new connections and handling disconnections.

### b. Broadcast strategy
Ticks are generated in a dedicated thread. Broadcasting is currently done by iterating over a list of connected client file descriptors and writing directly to them. This is a simple O(N) approach. For production systems with thousands of clients, we would use a thread pool or multicast (UDP) for market data, but TCP unicast is implemented as per shared requirements.

### c. Slow client detection
We use non-blocking sockets. If `send` returns `EAGAIN`, it means the kernel write buffer is full (slow client). In this implementation, we simply drop the packet for that client (or could disconnect them) to avoid blocking the generator thread.

## 2. Client-Side Design
### a. Socket programming decisions
The client uses a non-blocking TCP socket with `SO_RCVBUF` set to 4MB to absorb micro-bursts of data without packet loss at the kernel level. `TCP_NODELAY` is enabled to disable Nagle's algorithm, reducing latency for small updates.

### b. Why epoll over select/poll?
`epoll` scales O(1) with active connections, whereas `poll`/`select` scale O(N). While the client only has 1 connection, learning `epoll` is crucial for the "Feed Handler" role where it might connect to multiple venues.

### c. Message Handling
The client uses a persistent `std::vector<uint8_t>` buffer to accumulating incoming bytes. The `Parser` scans this buffer for complete messages, handling cases where a message is split across two `recv` calls (fragmentation) or multiple messages arrive in one packet (coalescing).

## 4. Error Handling
*   **Disconnections**: Detected via `recv` returning 0 or `EPOLLRDHUP`. The client attempts to reconnect indefinitely with a 1-second backoff.
*   **Checksum Failure**: If a message fails checksum validation, it is logged and the parser attempts to continue (though synchronization might be lost without a magic header).
