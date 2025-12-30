# Critical Thinking Questions

## Exchange Simulator (Server)
**1. How do you efficiently broadcast to multiple clients without blocking?**
Using non-blocking I/O (`O_NONBLOCK`). We iterate through clients and attempt `send()`. If `send` returns `EAGAIN`, we stop sending to that client for this cycle or buffer locally. For true concurrency, we could use multiple broadcast threads or `io_uring`.

**2. What happens when a client's TCP send buffer fills up?**
`send()` returns `EAGAIN` or `EWOULDBLOCK`. The server must decide whether to buffer the data (memory usage risk) or drop it (data loss). In Market Data, dropping (and expecting client to request Snapshot/Recovery) is common for slow consumers.

**3. How do you ensure fair distribution when some clients are slower?**
If we iterate sequentially, late clients might get data slightly later. We can shuffle the client list each tick. Slow clients should be disconnected or dropped to "slow lane" to not penalize fast clients.

**4. How would you handle 1000+ concurrent client connections?**
`epoll` handles this efficiently. However, broadcasting linear loop becomes the bottleneck. We would need a tree-based broadcast or multicast (UDP) architecture.

## TCP Client
**1. Why use epoll edge-triggered instead of level-triggered?**
Edge-triggered notifies only when state changes (new data arrives), reducing system calls compared to Level-triggered which notifies repeatedly as long as data exists. It requires carefully draining the socket (loop `recv` until `EAGAIN`).

**2. How do you handle EAGAIN?**
Stop reading and wait for next `epoll_wait` event.

**3. What happens if kernel buffer fills up?**
TCP Window closes. The server detects this via `EAGAIN` on send and may drop the connection.

**4. How do you detect silent connection drop?**
TCP Keep-Alive or Application-level Heartbeats. We implemented the *concept* of heartbeats in protocol (though simpler disconnect logic is used for demo).

## Binary Parser
**1. How do you buffer incomplete messages?**
Copy received bytes to a `std::vector` (or ring buffer). Only remove bytes from the front when a full message is successfully parsed.

**2. What happens when you detect a sequence gap?**
We increment a "Sequence Gap" counter. In a real system, we would issue a `Retransmission Request` (Snapshot reconstruction).

## Lock-Free Symbol Cache
**1. How do you prevent readers from seeing inconsistent state?**
We use a **SeqLock** (Sequence Lock). Writer increments a sequence counter (odd = writing, even = done). Reader checks sequence before and after reading; if different or odd, it retries.

**2. What memory ordering?**
`release` for writer updates, `acquire` for reader checks.

**3. How do you handle cache line bouncing?**
Padding the struct/atomic variables to cache line size (64 bytes) helps, though for 100 symbols it's less critical than for 10,000.
