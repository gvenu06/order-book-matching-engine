#include <gtest/gtest.h>

#include <vector>

#include "ob/engine.hpp"
#include "ob/order_book.hpp"

using namespace ob;

namespace {
struct Collector {
    std::vector<Trade> trades;
    void operator()(const Trade& t) { trades.push_back(t); }
};
}

TEST(OrderBook, RestsWhenNoCross) {
    OrderBook b;
    Collector c;
    b.add(1, Side::Buy, 100, 10, c);
    b.add(2, Side::Sell, 101, 5, c);
    EXPECT_TRUE(c.trades.empty());
    EXPECT_EQ(b.best_bid(), 100u);
    EXPECT_EQ(b.best_ask(), 101u);
}

TEST(OrderBook, PriceTimePriority) {
    OrderBook b;
    Collector c;
    b.add(1, Side::Sell, 101, 5, c);
    b.add(2, Side::Sell, 100, 5, c);
    b.add(3, Side::Sell, 100, 5, c);
    b.add(4, Side::Buy, 101, 12, c);
    ASSERT_EQ(c.trades.size(), 3u);
    EXPECT_EQ(c.trades[0].maker, 2u);
    EXPECT_EQ(c.trades[1].maker, 3u);
    EXPECT_EQ(c.trades[2].maker, 1u);
    EXPECT_EQ(c.trades[2].qty, 2u);
    EXPECT_EQ(b.depth(Side::Sell, 101), 3u);
    EXPECT_FALSE(b.has_bid());
}

TEST(OrderBook, PartialFillRestsRemainder) {
    OrderBook b;
    Collector c;
    b.add(1, Side::Sell, 100, 4, c);
    b.add(2, Side::Buy, 100, 10, c);
    EXPECT_EQ(b.best_bid(), 100u);
    EXPECT_EQ(b.depth(Side::Buy, 100), 6u);
    EXPECT_FALSE(b.has_ask());
}

TEST(OrderBook, CancelUpdatesBest) {
    OrderBook b;
    Collector c;
    b.add(1, Side::Buy, 100, 1, c);
    b.add(2, Side::Buy, 98, 1, c);
    EXPECT_TRUE(b.cancel(1));
    EXPECT_EQ(b.best_bid(), 98u);
    EXPECT_FALSE(b.cancel(1));
    EXPECT_TRUE(b.cancel(2));
    EXPECT_FALSE(b.has_bid());
}

TEST(OrderBook, CancelMiddleOfQueue) {
    OrderBook b;
    Collector c;
    b.add(1, Side::Sell, 100, 1, c);
    b.add(2, Side::Sell, 100, 1, c);
    b.add(3, Side::Sell, 100, 1, c);
    b.cancel(2);
    b.add(4, Side::Buy, 100, 2, c);
    ASSERT_EQ(c.trades.size(), 2u);
    EXPECT_EQ(c.trades[0].maker, 1u);
    EXPECT_EQ(c.trades[1].maker, 3u);
}

TEST(OrderBook, ExecuteSweepsLevels) {
    OrderBook b;
    Collector c;
    b.add(1, Side::Buy, 100, 5, c);
    b.add(2, Side::Buy, 99, 5, c);
    Qty f = b.execute(9, Side::Sell, 7, c);
    EXPECT_EQ(f, 7u);
    EXPECT_EQ(b.best_bid(), 99u);
    EXPECT_EQ(b.depth(Side::Buy, 99), 3u);
}

TEST(OrderBook, BestScansAcrossWords) {
    OrderBook b;
    Collector c;
    b.add(1, Side::Sell, 5, 1, c);
    b.add(2, Side::Sell, 700, 1, c);
    b.cancel(1);
    EXPECT_EQ(b.best_ask(), 700u);
    b.add(3, Side::Buy, 3, 1, c);
    b.add(4, Side::Buy, 640, 1, c);
    b.cancel(4);
    EXPECT_EQ(b.best_bid(), 3u);
}

TEST(Engine, PipelinedMatchesInline) {
    proto::Encoder enc;
    for (OrderId i = 1; i <= 2000; ++i) {
        enc.add(i, i % 2 ? Side::Buy : Side::Sell, 1000 + (i * 7) % 20, 10 + i % 5);
        if (i % 3 == 0) enc.cancel(i - 1);
        if (i % 11 == 0) enc.execute(100000 + i, Side::Buy, 15);
    }
    Engine a, b;
    auto sa = a.run_inline(enc.bytes());
    auto sb = b.run_pipelined(enc.bytes(), 64);
    EXPECT_EQ(sa.events, sb.events);
    EXPECT_EQ(sa.trades, sb.trades);
    EXPECT_EQ(sa.traded_qty, sb.traded_qty);
    EXPECT_EQ(a.book().best_bid(), b.book().best_bid());
    EXPECT_EQ(a.book().best_ask(), b.book().best_ask());
}
