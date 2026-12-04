#include <gtest/gtest.h>

#include <vector>

#include "ob/protocol.hpp"

using namespace ob;
using namespace ob::proto;

TEST(Protocol, RoundTrip) {
    Encoder enc;
    enc.add(0x0102030405060708ull, Side::Sell, 30123, 77);
    enc.cancel(42);
    enc.execute(9, Side::Buy, 500);
    std::vector<Event> out;
    Decoder dec(enc.bytes());
    EXPECT_EQ(dec.for_each([&](const Event& e) { out.push_back(e); }), 3u);
    ASSERT_EQ(out.size(), 3u);
    EXPECT_EQ(out[0].type, MsgType::Add);
    EXPECT_EQ(out[0].id, 0x0102030405060708ull);
    EXPECT_EQ(out[0].side, Side::Sell);
    EXPECT_EQ(out[0].price, 30123u);
    EXPECT_EQ(out[0].qty, 77u);
    EXPECT_EQ(out[1].type, MsgType::Cancel);
    EXPECT_EQ(out[1].id, 42u);
    EXPECT_EQ(out[2].type, MsgType::Execute);
    EXPECT_EQ(out[2].qty, 500u);
}

TEST(Protocol, StopsOnTruncatedMessage) {
    Encoder enc;
    enc.add(1, Side::Buy, 10, 10);
    enc.add(2, Side::Buy, 10, 10);
    auto b = enc.bytes();
    Decoder dec(b.subspan(0, b.size() - 3));
    EXPECT_EQ(dec.for_each([](const Event&) {}), 1u);
    EXPECT_EQ(dec.consumed(), kAddLen);
}

TEST(Protocol, StopsOnUnknownType) {
    std::vector<std::byte> b(4, std::byte{'Z'});
    Decoder dec(b);
    EXPECT_EQ(dec.for_each([](const Event&) {}), 0u);
}
