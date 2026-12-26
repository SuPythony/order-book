#pragma once

#include <cstdint>

namespace ob {

using OrderId = std::uint64_t;
using Price = std::int64_t;
using Quantity = std::uint64_t;

enum class Side : std::uint8_t { Buy, Sell };

// Best Bid and Offer
struct BBO {
    Price bid_price{};
    Quantity bid_qty{};
    Price offer_price{};
    Quantity offer_qty{};

    bool operator==(const BBO&) const = default;
};

struct ExecutionFill {
    Price price{};
    Quantity qty{};
    Side aggressor{};
    bool valid{};

    ExecutionFill() : valid{false} {}
    ExecutionFill(Price p, Quantity q, Side s) : price{p}, qty{q}, aggressor{s}, valid{true} {}
    bool operator==(const ExecutionFill&) const = default;
};

}