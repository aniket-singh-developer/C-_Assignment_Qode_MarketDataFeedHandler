# Market Data Feed Handler - Design Document

## 1. System Architecture

### a. Client-Server Diagram
```mermaid
graph TD
    subgraph "Exchange Simulator (Server)"
        TG[Tick Generator (GBM)] -->|Ticks| SM[Server Manager]
        SM -->|TCP/Binary| EP_S[Epoll Server]
    end

    subgraph "Feed Handler (Client)"
        EP_C[Epoll Client] -->|Binary Data| P[Parser]
        P -->|Updates| C[Lock-Free Cache]
        C -->|State| V[Visualizer]
    end

    EP_S -->|Network| EP_C
```

### b. Thread Model
*   **Server**:
    *   **Main Thread**: Handles `epoll` events (accepting connections, handling disconnections).
    *   **Tick Thread**: Generates market ticks using GBM and pushes them to a broadcast queue or directly writes to client sockets (non-blocking). To ensure low latency and handle high throughput, we might combine generation and broadcasting or use a ring buffer. For simplicity and performance, a single-threaded reactor pattern where tick generation happens in the main loop or a dedicated thread pushing to the main loop is ideal. Given the requirement for 500K msgs/sec, a dedicated thread for generation + broadcasting is best.
*   **Client**:
    *   **Network Thread**: Runs the `epoll` loop, handles `recv()`, and parses messages. It updates the Symbol Cache directly.
    *   **Visualization Thread**: Periodically (every 500ms) polls the Symbol Cache and updates the terminal.

### c. Data Flow
1.  **Generation**: `TickGenerator` computes new price `S` using GBM.
2.  **Packetization**: `ExchangeSimulator` wraps the tick in a binary header (seq num, timestamp).
3.  **Transmission**: Server sends data over TCP to all connected clients.
4.  **Reception**: Client's `MarketDataSocket` reads data into a 4MB buffer.
5.  **Parsing**: `Parser` validates header, checksum, and extracts fields.
6.  **State Update**: `Parser` updates `MarketState` in `SymbolCache` using atomic operations.
7.  **Display**: `Visualizer` reads `MarketState` and prints formatted table.

## 2. Geometric Brownian Motion
### a. Mathematical Formulation
$dS = \mu S dt + \sigma S dW$
Discretized: $S_{t+\Delta t} = S_t \exp((\mu - \frac{\sigma^2}{2})\Delta t + \sigma \sqrt{\Delta t} Z)$
Where $Z \sim N(0,1)$.

### b. Implementation
We use the Box-Muller transform to generate standard normal random variables from uniform random numbers.
```cpp
double u1 = dist(rng);
double u2 = dist(rng);
double z0 = sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
```

## 3. Network Layer Design
### a. Server Epoll
*   Level-triggered (default) or Edge-triggered. The requirement asks for **Edge-triggered**.
*   We will use `EPOLLET` mode.
*   Non-blocking I/O is mandatory.

### b. Client Epoll
*   Also `EPOLLET`.
*   Connects to server.
*   On `EPOLLIN`, reads until `EAGAIN`.

### c. Flow Control
*   If a client is slow (send buffer full, `EAGAIN` on write), the server will drop messages or disconnect the client to prevent backpressure on other clients. For this assignment, we will implement a basic "drop if full" or "disconnect if full" policy.

## 4. Memory Management
*   **Zero-Copy**: We read from the socket into a large pre-allocated buffer (e.g., 64KB chunks or a ring buffer). The parser casts pointers to structures directly within this buffer (checking bounds).
*   **No Dynamic Allocation**: No `new`/`malloc` in the hot path.

## 5. Concurrency Model: Lock-Free Cache
*   **Structure**: `MarketState` struct contains prices and quantities.
*   **Writer**: Single writer (Network Thread). Uses `std::memory_order_release` after writing all fields. Actually, to ensure consistency of multiple fields (Bid + Ask), we might need a `seqlock` pattern or simply rely on `std::atomic` if fields are updated independently.
*   Since the requirement asks for "consistent (no torn reads)", standard atomics on individual `double`s aren't enough for the whole struct.
*   **Approach**: We will use a **SeqLock** (Sequence Lock) pattern using `std::atomic<uint64_t> sequence`.
    *   **Writer**: `seq.fetch_add(1, release)` (mark odd) -> update fields -> `seq.fetch_add(1, release)` (mark even).
    *   **Reader**: Read `seq` -> Read fields -> Read `seq` again. If `seq` is odd or changed, retry.

## 6. Visualization
*   Uses `printf` with ANSI escape codes for cursor positioning (`\033[H`).
*   Double buffering logic: Build string in memory, then print once to avoid flicker.

## 7. Performance Optimization
*   **Optimization**: `SIMD` not strictly required but `O3` flag is.
*   **Latency**: Measured using `clock_gettime(CLOCK_REALTIME)` or `std::chrono::high_resolution_clock`.
