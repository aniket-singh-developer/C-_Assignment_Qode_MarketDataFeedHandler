#pragma once

#include <cstdint>
#include <cstring>
#include <vector>

// Constants
constexpr uint16_t MARKET_DATA_PORT = 9876;
constexpr uint8_t MSG_TYPE_TRADE = 0x01;
constexpr uint8_t MSG_TYPE_QUOTE = 0x02;
constexpr uint8_t MSG_TYPE_HEARTBEAT = 0x03;
constexpr size_t MAX_MSG_SIZE = 1024; // Safe upper bound
constexpr uint8_t SUBSCRIPTION_CMD = 0xFF;

#pragma pack(push, 1)

// Message Header (16 bytes)
struct MessageHeader {
    uint16_t msg_type;
    uint32_t seq_num;
    uint64_t timestamp; // Nanoseconds since epoch
    uint16_t symbol_id;
};

// Trade Payload (12 bytes)
struct TradePayload {
    double price;
    uint32_t quantity;
};

// Quote Payload (24 bytes)
struct QuotePayload {
    double bid_price;
    uint32_t bid_quantity;
    double ask_price;
    uint32_t ask_quantity;
};

// Subscription Message (Client -> Server)
struct SubscriptionRequestHeader {
    uint8_t command; // 0xFF
    uint16_t count;
    // Followed by count * uint16_t symbol_ids
};

#pragma pack(pop)

// Helper to calculate checksum (XOR of all previous bytes)
inline uint32_t calculate_checksum(const void* data, size_t len) {
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    uint32_t checksum = 0;
    // In a real scenario, this might be a more complex CRC, 
    // but the requirements say "Validate simple checksum (last 4 bytes of message = XOR of all previous bytes)"
    // Wait, the requirements say "last 4 bytes of message = XOR of all previous bytes". 
    // The header+payload structure didn't explicitly show a checksum field in the partial description,
    // but the requirements section "Binary Protocol Parser" says:
    // "Validate simple checksum (last 4 bytes of message = XOR of all previous bytes)"
    // This implies every message has a 4-byte trailer.
    
    // Let's iterate and XOR. 
    // NOTE: The description says "XOR of all previous bytes". 
    // So if message is N bytes total, checksum is at N-4. 
    // Checksum = Byte[0] ^ Byte[1] ... ^ Byte[N-5].
    // Ideally we return the calculated checksum to compare/append.
    
    for (size_t i = 0; i < len; ++i) {
        // We usually XOR into a 32-bit integer or just byte-by-byte?
        // "XOR of all previous bytes" usually implies a byte-width XOR accumulated, 
        // or a 4-byte word XOR?
        // "Validate simple checksum (last 4 bytes of message = XOR of all previous bytes)"
        // If the result is 4 bytes, it likely means we process the data in 4-byte chunks or 
        // we just XOR bytes and store it in a 4-byte field (which would leave 3 bytes 0 if it's just 8-bit XOR).
        // Let's assume it means "XOR sum of 32-bit words" or similar, OR it interprets the byte stream as a sequence of bytes
        // and computes a 32-bit hash. 
        // HOWEVER, "XOR of all previous bytes" strongly suggests a simple byte-wise XOR accumulated into a value.
        // If the target is 4 bytes, maybe it is a rolling XOR or just `chk = chk ^ (val << shift)`.
        
        // Let's implement a simple variant: XOR each byte into the result, rotating or just summing? 
        // Given "Simple checksum", and "XOR of all previous bytes", it might literally mean:
        // uint32_t checksum = 0;
        // for (byte b : data) checksum ^= b; -> This only fills 1 byte.
        
        // Let's assume it wants a 4-byte aligned XOR.
        // We will assume the message length excluding checksum is a multiple of 4, or we handle tail.
        // Actually, for simplicity and robustness given the ambiguity, let's implement a 
        // Longitudinal Redundancy Check (LRC) style XOR for 32-bit words.
        // But since the payload sizes (12, 24) + header (16) are multiples of 4, we can do 32-bit word XOR.
    }
    return 0; // Placeholder, needed implementation decision.
}

// Correct interpretation of "last 4 bytes ... XOR of all previous bytes"
// We will XOR 32-bit chunks.
inline uint32_t calculate_checksum32(const void* data, size_t len) {
    const uint32_t* words = static_cast<const uint32_t*>(data);
    size_t num_words = len / 4;
    uint32_t checksum = 0;
    for (size_t i = 0; i < num_words; ++i) {
        checksum ^= words[i];
    }
    // Handle remaining bytes if any (though our structs are aligned)
    const uint8_t* remainder = static_cast<const uint8_t*>(data) + (num_words * 4);
    uint32_t last_word = 0;
    for (size_t i = 0; i < len % 4; ++i) {
        last_word |= (remainder[i] << (8 * i));
    }
    checksum ^= last_word;
    return checksum;
}
