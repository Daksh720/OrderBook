#pragma once

#include <variant>
#include <string>
#include <chrono>
#include "Types.h"
#include "OrderType.h"

enum class FeedOpcode {
    NewOrder,
    CancelOrder,
    ModifyOrder,
    Trade,
    DepthRebuild
};

struct NewOrderMessage {
    FeedOpcode opcode = FeedOpcode::NewOrder;
    OrderId orderId;
    Side side;
    Price price;
    Quantity quantity;
    OrderType orderType;
    std::chrono::system_clock::time_point timestamp;
};

struct CancelOrderMessage {
    FeedOpcode opcode = FeedOpcode::CancelOrder;
    OrderId orderId;
    std::chrono::system_clock::time_point timestamp;
};

struct ModifyOrderMessage {
    FeedOpcode opcode = FeedOpcode::ModifyOrder;
    OrderId orderId;
    Side side;
    Price newPrice;
    Quantity newQuantity;
    std::chrono::system_clock::time_point timestamp;
};

struct TradeMessage {
    FeedOpcode opcode = FeedOpcode::Trade;
    OrderId buyOrderId;
    OrderId sellOrderId;
    Price price;
    Quantity quantity;
    std::chrono::system_clock::time_point timestamp;
};

struct DepthPriceRow {
    Price price;
    Quantity quantity;
    int orderCount;
};

struct DepthRebuildMsg {
    FeedOpcode opcode = FeedOpcode::DepthRebuild;
    std::vector<DepthPriceRow> bids;
    std::vector<DepthPriceRow> asks;
    std::chrono::system_clock::time_point timestamp;
    uint64_t sequenceNumber;
};

using FeedEnvelope = std::variant<
    NewOrderMessage,
    CancelOrderMessage,
    ModifyOrderMessage,
    TradeMessage,
    DepthRebuildMsg
>;

struct IngestMetrics {
    uint64_t messagesProcessed = 0;
    uint64_t newOrders = 0;
    uint64_t cancellations = 0;
    uint64_t modifications = 0;
    uint64_t trades = 0;
    uint64_t snapshots = 0;
    uint64_t errors = 0;
    uint64_t sequenceGaps = 0;
    std::chrono::microseconds totalProcessingTime{0};
    std::chrono::microseconds maxLatency{0};
    std::chrono::microseconds minLatency{std::chrono::microseconds::max()};

    void Reset() {
        messagesProcessed = 0;
        newOrders = 0;
        cancellations = 0;
        modifications = 0;
        trades = 0;
        snapshots = 0;
        errors = 0;
        sequenceGaps = 0;
        totalProcessingTime = std::chrono::microseconds{0};
        maxLatency = std::chrono::microseconds{0};
        minLatency = std::chrono::microseconds::max();
    }

    double GetAverageLatencyMicros() const {
        if (messagesProcessed == 0) return 0.0;
        return static_cast<double>(totalProcessingTime.count()) / messagesProcessed;
    }
};
