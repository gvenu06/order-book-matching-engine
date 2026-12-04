#pragma once
#include <cstdint>

namespace ob {

using OrderId = std::uint64_t;
using Price = std::uint32_t;
using Qty = std::uint32_t;

enum class Side : std::uint8_t { Buy = 0, Sell = 1 };

struct Trade {
    OrderId maker;
    OrderId taker;
    Price price;
    Qty qty;
};

}
