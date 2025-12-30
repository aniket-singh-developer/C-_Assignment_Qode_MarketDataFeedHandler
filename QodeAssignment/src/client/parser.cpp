#include "parser.h"
#include "../common/cache.h"
#include "../common/latency_tracker.h"
#include <iostream>
#include <time.h>

Parser::Parser(SymbolCache &cache, LatencyTracker &tracker)
    : cache_(cache), tracker_(tracker), last_seq_num_(0),
      messages_processed_(0), sequence_gaps_(0) {}

size_t Parser::parse(const uint8_t *buffer, size_t len) {
  size_t offset = 0;

  // While we have enough data for at least a header
  while (offset + sizeof(MessageHeader) <= len) {
    const MessageHeader *header =
        reinterpret_cast<const MessageHeader *>(buffer + offset);

    // Determine payload size based on type
    size_t payload_len = 0;
    if (header->msg_type == MSG_TYPE_TRADE) {
      payload_len = sizeof(TradePayload);
    } else if (header->msg_type == MSG_TYPE_QUOTE) {
      payload_len = sizeof(QuotePayload);
    } else {
      // Handle unknown or heartbeat?
      // If known heartbeat size, set it. Assuming 0 for heartbeat payload.
      // But we have a checksum (4 bytes) at the end.
    }

    size_t total_msg_len =
        sizeof(MessageHeader) + payload_len + sizeof(uint32_t); // + checksum

    if (offset + total_msg_len > len) {
      // Not enough data for full message + checksum
      break;
    }

    // Validate Checksum
    // Checksum is at the end of the message
    // The data to checksum is total_msg_len - 4 bytes
    uint32_t calc_chk =
        calculate_checksum32(buffer + offset, total_msg_len - sizeof(uint32_t));
    uint32_t received_chk = *reinterpret_cast<const uint32_t *>(
        buffer + offset + total_msg_len - sizeof(uint32_t));

    if (calc_chk != received_chk) {
      // Checksum failed! Corrupt message.
      std::cerr << "Checksum failed! calc=" << calc_chk
                << " recv=" << received_chk << std::endl;
    }

    // Check Sequence
    if (header->seq_num != last_seq_num_ + 1 && last_seq_num_ != 0) {
      sequence_gaps_++;
    }
    last_seq_num_ = header->seq_num;

    // Update Cache
    if (header->msg_type == MSG_TYPE_TRADE) {
      const TradePayload *trade = reinterpret_cast<const TradePayload *>(
          buffer + offset + sizeof(MessageHeader));
      cache_.updateTrade(header->symbol_id, *trade, header->timestamp);
    } else if (header->msg_type == MSG_TYPE_QUOTE) {
      const QuotePayload *quote = reinterpret_cast<const QuotePayload *>(
          buffer + offset + sizeof(MessageHeader));
      cache_.updateQuote(header->symbol_id, *quote, header->timestamp);
    }

    // Record Latency
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    uint64_t now = (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec;
    if (now > header->timestamp) {
      tracker_.record(now - header->timestamp);
    }

    messages_processed_++;
    offset += total_msg_len;
  }

  return offset;
}
