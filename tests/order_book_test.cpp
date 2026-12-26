#include <gtest/gtest.h>
#include <ob/order_book.hpp>
#include <ob/types.hpp>
#include <vector>

constexpr std::size_t N = 4;

class OrderBookTest: public testing::Test {
protected:
    ob::OrderBook<N> book;
};

class OrderBookBBO : public OrderBookTest {};

TEST_F(OrderBookBBO, EmptyBookReturnsEmptyBBO) {
    ob::BBO bbo = book.get_bbo();
    EXPECT_EQ(bbo.bid_qty, 0);
    EXPECT_EQ(bbo.offer_qty, 0);
}

TEST_F(OrderBookBBO, BestBidOfferCorrect) {
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 1, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 2, 2, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Sell, 3, 1, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Sell, 4, 2, 1));
    ob::BBO bbo = book.get_bbo();
    EXPECT_EQ(bbo.bid_price, 2);
    EXPECT_EQ(bbo.bid_qty, 1);
    EXPECT_EQ(bbo.offer_price, 1);
    EXPECT_EQ(bbo.offer_qty, 1);
}

class OrderBookAdd : public OrderBookTest {};

TEST_F(OrderBookAdd, FIFOPreserved) {
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 1, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 3, 1, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 2, 1, 1));
    std::vector<ob::OrderId> orders = book.get_orders(ob::Side::Buy, 1);
    EXPECT_EQ(orders, (std::vector<ob::OrderId>{1, 3, 2}));
}

TEST_F(OrderBookAdd, SamePriceQtySummed) {
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 5, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 2, 5, 2));
    ob::BBO bbo = book.get_bbo();
    EXPECT_EQ(bbo.bid_price, 5);
    EXPECT_EQ(bbo.bid_qty, 3);
}

TEST_F(OrderBookAdd, DuplicateIdsRejected) {
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 1, 1));
    EXPECT_FALSE(book.add_order(ob::Side::Buy, 1, 2, 2));
    EXPECT_FALSE(book.add_order(ob::Side::Sell, 1, 3, 3));
}

TEST_F(OrderBookAdd, ZeroQtyRejected) {
    ASSERT_FALSE(book.add_order(ob::Side::Buy, 1, 1, 0));
}

TEST_F(OrderBookAdd, AddToFullBookRejected) {
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 1, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 2, 1, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 3, 1, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 4, 1, 1));
    EXPECT_FALSE(book.add_order(ob::Side::Buy, 5, 1, 1));
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 1), (std::vector<ob::OrderId>{1, 2, 3, 4}));
}

class OrderBookCancel : public testing::Test {
public:
    void SetUp() override {
        ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 2, 1));
        ASSERT_TRUE(book.add_order(ob::Side::Buy, 2, 2, 2));
        ASSERT_TRUE(book.add_order(ob::Side::Buy, 3, 2, 3));
        ASSERT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{1, 2, 3}));
    }

protected:
    ob::OrderBook<N> book;
};

TEST_F(OrderBookCancel, CancelFromFront) {
    ASSERT_TRUE(book.cancel_order(1));
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{2, 3}));
}

TEST_F(OrderBookCancel, CancelFromMiddle) {
    ASSERT_TRUE(book.cancel_order(2));
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{1, 3}));
}

TEST_F(OrderBookCancel, CancelFromBack) {
    ASSERT_TRUE(book.cancel_order(3));
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{1, 2}));
}

TEST_F(OrderBookCancel, LastCancelExposesNextLevel) {
    ob::BBO bbo;
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 4, 1, 1));
    ASSERT_TRUE(book.cancel_order(1));
    bbo = book.get_bbo();
    ASSERT_EQ(bbo.bid_price, 2);
    ASSERT_TRUE(book.cancel_order(2));
    bbo = book.get_bbo();
    ASSERT_EQ(bbo.bid_price, 2);
    ASSERT_TRUE(book.cancel_order(3));
    bbo = book.get_bbo();
    EXPECT_EQ(bbo.bid_price, 1);
}

TEST_F(OrderBookCancel, CancelFreesSlot) {
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 4, 2, 1));
    ASSERT_FALSE(book.add_order(ob::Side::Buy, 5, 1, 1));
    ASSERT_TRUE(book.cancel_order(2));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 5, 1, 1));
}

TEST_F(OrderBookCancel, IncorrectIdsRejected) {
    EXPECT_FALSE(book.cancel_order(4));
    ASSERT_TRUE(book.cancel_order(1));
    EXPECT_FALSE(book.cancel_order(1));
}

class OrderBookReplace : public testing::Test {
public:
    void SetUp() override {
        ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 2, 1));
    }

protected:
    ob::OrderBook<N> book;
};

TEST_F(OrderBookReplace, ReplaceWithNewId) {
    ASSERT_TRUE(book.replace_order(1, 2, 1, 3));
    ob::BBO bbo = book.get_bbo();
    EXPECT_EQ(bbo.bid_price, 1);
    EXPECT_EQ(bbo.bid_qty, 3);
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{}));
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 1), (std::vector<ob::OrderId>{2}));
}

TEST_F(OrderBookReplace, ReplaceWithCurrentId) {
    ASSERT_TRUE(book.replace_order(1, 1, 1, 3));
    ob::BBO bbo = book.get_bbo();
    EXPECT_EQ(bbo.bid_price, 1);
    EXPECT_EQ(bbo.bid_qty, 3);
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{}));
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 1), (std::vector<ob::OrderId>{1}));
}

TEST_F(OrderBookReplace, ReplaceWithExistingIdFails) {
    ASSERT_TRUE(book.add_order(ob::Side::Sell, 2, 1, 1));
    ASSERT_FALSE(book.replace_order(1, 2, 1, 1));
}

TEST_F(OrderBookReplace, ReplaceMovesOrderToBack) {
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 2, 2, 1));
    ASSERT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{1, 2}));
    ASSERT_TRUE(book.replace_order(1,1, 2, 2));
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{2, 1}));
}

class OrderBookExecute : public testing::Test {
public:
    void SetUp() override {
        ASSERT_TRUE(book.add_order(ob::Side::Buy, 2, 1, 1));
        ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 1, 5));
    }

protected:
    ob::OrderBook<N> book;
};

TEST_F(OrderBookExecute, PartialFill) {
    ob::ExecutionFill fill = book.execute_order(1, 3);
    EXPECT_TRUE(fill.valid);
    EXPECT_EQ(fill.price, 1);
    EXPECT_EQ(fill.qty, 3);
    EXPECT_EQ(fill.aggressor, ob::Side::Sell);
    ob::BBO bbo = book.get_bbo();
    EXPECT_EQ(bbo.bid_price, 1);
    EXPECT_EQ(bbo.bid_qty, 3);
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 1), (std::vector<ob::OrderId>{2, 1}));
}

TEST_F(OrderBookExecute, FullFill) {
    ob::ExecutionFill fill = book.execute_order(1, 5);
    EXPECT_TRUE(fill.valid);
    EXPECT_EQ(fill.price, 1);
    EXPECT_EQ(fill.qty, 5);
    EXPECT_EQ(fill.aggressor, ob::Side::Sell);
    ob::BBO bbo = book.get_bbo();
    EXPECT_EQ(bbo.bid_price, 1);
    EXPECT_EQ(bbo.bid_qty, 1);
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 1), (std::vector<ob::OrderId>{2}));
}

TEST_F(OrderBookExecute, FillHigherQtyThanAvailable) {
    ob::ExecutionFill fill = book.execute_order(1, 6);
    EXPECT_TRUE(fill.valid);
    EXPECT_EQ(fill.price, 1);
    EXPECT_EQ(fill.qty, 5);
    EXPECT_EQ(fill.aggressor, ob::Side::Sell);
    ob::BBO bbo = book.get_bbo();
    EXPECT_EQ(bbo.bid_price, 1);
    EXPECT_EQ(bbo.bid_qty, 1);
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 1), (std::vector<ob::OrderId>{2}));
}

TEST_F(OrderBookExecute, InvalidFills) {
    ob::ExecutionFill fill = book.execute_order(3, 2);
    EXPECT_FALSE(fill.valid);
    fill = book.execute_order(1, 0);
    EXPECT_FALSE(fill.valid);
}