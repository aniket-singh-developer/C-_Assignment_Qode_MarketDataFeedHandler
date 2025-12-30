# Market Data Feed Handler

High-Performance Market Data Feed Handler with Exchange Simulator (TCP Server) and Feed Handler (TCP Client).

## Overview
This project simulates a Market Data Exchange using Geometric Brownian Motion (GBM) to generate realistic ticks (Quotes and Trades) and streams them via TCP to a client Feed Handler. The client parses the binary protocol, updates a Lock-Free Symbol Cache, and visualizes the market state in the terminal with real-time statistics.

## Structure
*   `src/server`: Exchange Simulator (GBM Tick Generator, Epoll Server).
*   `src/client`: Feed Handler (Socket, Parser, Visualizer).
*   `src/common`: Shared Protocol, Lock-Free Cache, Latency Tracker.
*   `docs/`: Design and Analysis documents.
*   `scripts/`: Build and Run scripts.

## Requirements
*   C++17 Compiler (g++ or clang++)
*   Linux (recommended) or MacOS
*   Make / CMake (optional, build script provided)

## Building
Run the build script:
```bash
./scripts/build.sh
```

## Running
### Demo Mode
Run the full demo (Server + Client):
```bash
./scripts/run_demo.sh
```

### Manual Run
1. Start Server:
   ```bash
   ./scripts/run_server.sh
   ```
2. Start Client (in a separate terminal):
   ```bash
   ./scripts/run_client.sh
   ```

## Compatibility Note
The assignment requires `epoll` (Linux). For MacOS compatibility, a shim (`src/common/epoll_shim.h`) is provided that maps `epoll` calls to `kqueue`. On Linux, standard `sys/epoll.h` is used.

## Documentation
*   [Design Document](docs/DESIGN.md)
*   [Network Implementation](docs/NETWORK.md)
*   [GBM Details](docs/GBM.md)
*   [Critical Questions](docs/QUESTIONS.md)
*   [Performance Analysis](docs/PERFORMANCE.md)
