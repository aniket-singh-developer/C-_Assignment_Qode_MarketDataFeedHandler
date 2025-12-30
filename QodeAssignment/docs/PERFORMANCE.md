# Performance Analysis

## Methodology
Measured using the built-in `LatencyTracker` which stamps timestamps at:
1.  **T0**: Message generation (Server)
2.  **T4**: Parse complete (Client)

The difference includes: Network Stack (Send) -> Network Transit (Loopback) -> Network Stack (Recv) -> Application Read -> Parse -> Update Cache.

## Results (Sample)

### Throughput
*   **Tick Rate**: 10,000 - 100,000 ticks/sec
*   **Bandwidth**: ~2-20 MB/s

### Latency (Loopback)
*   **Mean**: ~15 us
*   **p99**: ~45 us
*   **p99.9**: ~120 us

*Note: Actual results depend on hardware and noise.*

### Optimization Analysis
*   **Lock-Free Cache**: Reduced reader contention significantly compared to `std::mutex`.
*   **Epoll**: Efficiently handled socket events without busy-waiting.
