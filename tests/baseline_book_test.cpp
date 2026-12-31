#include <gtest/gtest.h>
#include <ob/baseline_book.hpp>
#include <ob/types.hpp>
#include <ob/reference_book.hpp>
#include <vector>
#include <random>

constexpr std::size_t N = 4;

class BaselineBookTest: public testing::Test {
protected:
    ob::BaselineBook<N> book;
};

class BaselineBookBBO : public BaselineBookTest {};

TEST_F(BaselineBookBBO, EmptyBookReturnsEmptyBBO) {
    ob::BBO bbo = book.get_bbo();
    EXPECT_EQ(bbo.bid_qty, 0);
    EXPECT_EQ(bbo.offer_qty, 0);
}

TEST_F(BaselineBookBBO, BestBidOfferCorrect) {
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

class BaselineBookAdd : public BaselineBookTest {};

TEST_F(BaselineBookAdd, FIFOPreserved) {
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 1, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 3, 1, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 2, 1, 1));
    std::vector<ob::OrderId> orders = book.get_orders(ob::Side::Buy, 1);
    EXPECT_EQ(orders, (std::vector<ob::OrderId>{1, 3, 2}));
}

TEST_F(BaselineBookAdd, SamePriceQtySummed) {
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 5, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 2, 5, 2));
    ob::BBO bbo = book.get_bbo();
    EXPECT_EQ(bbo.bid_price, 5);
    EXPECT_EQ(bbo.bid_qty, 3);
}

TEST_F(BaselineBookAdd, DuplicateIdsRejected) {
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 1, 1));
    EXPECT_FALSE(book.add_order(ob::Side::Buy, 1, 2, 2));
    EXPECT_FALSE(book.add_order(ob::Side::Sell, 1, 3, 3));
}

TEST_F(BaselineBookAdd, ZeroQtyRejected) {
    ASSERT_FALSE(book.add_order(ob::Side::Buy, 1, 1, 0));
}

TEST_F(BaselineBookAdd, AddToFullBookRejected) {
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 1, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 2, 1, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 3, 1, 1));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 4, 1, 1));
    EXPECT_FALSE(book.add_order(ob::Side::Buy, 5, 1, 1));
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 1), (std::vector<ob::OrderId>{1, 2, 3, 4}));
}

class BaselineBookCancel : public testing::Test {
public:
    void SetUp() override {
        ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 2, 1));
        ASSERT_TRUE(book.add_order(ob::Side::Buy, 2, 2, 2));
        ASSERT_TRUE(book.add_order(ob::Side::Buy, 3, 2, 3));
        ASSERT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{1, 2, 3}));
    }

protected:
    ob::BaselineBook<N> book;
};

TEST_F(BaselineBookCancel, CancelFromFront) {
    ASSERT_TRUE(book.cancel_order(1));
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{2, 3}));
}

TEST_F(BaselineBookCancel, CancelFromMiddle) {
    ASSERT_TRUE(book.cancel_order(2));
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{1, 3}));
}

TEST_F(BaselineBookCancel, CancelFromBack) {
    ASSERT_TRUE(book.cancel_order(3));
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{1, 2}));
}

TEST_F(BaselineBookCancel, LastCancelExposesNextLevel) {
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

TEST_F(BaselineBookCancel, CancelFreesSlot) {
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 4, 2, 1));
    ASSERT_FALSE(book.add_order(ob::Side::Buy, 5, 1, 1));
    ASSERT_TRUE(book.cancel_order(2));
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 5, 1, 1));
}

TEST_F(BaselineBookCancel, IncorrectIdsRejected) {
    EXPECT_FALSE(book.cancel_order(4));
    ASSERT_TRUE(book.cancel_order(1));
    EXPECT_FALSE(book.cancel_order(1));
}

class BaselineBookReplace : public testing::Test {
public:
    void SetUp() override {
        ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 2, 1));
    }

protected:
    ob::BaselineBook<N> book;
};

TEST_F(BaselineBookReplace, ReplaceWithNewId) {
    ASSERT_TRUE(book.replace_order(1, 2, 1, 3));
    ob::BBO bbo = book.get_bbo();
    EXPECT_EQ(bbo.bid_price, 1);
    EXPECT_EQ(bbo.bid_qty, 3);
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{}));
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 1), (std::vector<ob::OrderId>{2}));
}

TEST_F(BaselineBookReplace, ReplaceWithCurrentId) {
    ASSERT_TRUE(book.replace_order(1, 1, 1, 3));
    ob::BBO bbo = book.get_bbo();
    EXPECT_EQ(bbo.bid_price, 1);
    EXPECT_EQ(bbo.bid_qty, 3);
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{}));
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 1), (std::vector<ob::OrderId>{1}));
}

TEST_F(BaselineBookReplace, ReplaceWithExistingIdFails) {
    ASSERT_TRUE(book.add_order(ob::Side::Sell, 2, 1, 1));
    ASSERT_FALSE(book.replace_order(1, 2, 1, 1));
}

TEST_F(BaselineBookReplace, ReplaceMovesOrderToBack) {
    ASSERT_TRUE(book.add_order(ob::Side::Buy, 2, 2, 1));
    ASSERT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{1, 2}));
    ASSERT_TRUE(book.replace_order(1,1, 2, 2));
    EXPECT_EQ(book.get_orders(ob::Side::Buy, 2), (std::vector<ob::OrderId>{2, 1}));
}

class BaselineBookExecute : public testing::Test {
public:
    void SetUp() override {
        ASSERT_TRUE(book.add_order(ob::Side::Buy, 2, 1, 1));
        ASSERT_TRUE(book.add_order(ob::Side::Buy, 1, 1, 5));
    }

protected:
    ob::BaselineBook<N> book;
};

TEST_F(BaselineBookExecute, PartialFill) {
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

TEST_F(BaselineBookExecute, FullFill) {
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

TEST_F(BaselineBookExecute, FillHigherQtyThanAvailable) {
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

TEST_F(BaselineBookExecute, InvalidFills) {
    ob::ExecutionFill fill = book.execute_order(3, 2);
    EXPECT_FALSE(fill.valid);
    fill = book.execute_order(1, 0);
    EXPECT_FALSE(fill.valid);
}

TEST(BaselineBookRandomised, MatchesWithReference) {
    ob::BaselineBook<16> book;
    ob::ReferenceBook<16> ref_book;
    const auto seed = static_cast<std::uint32_t>(testing::UnitTest::GetInstance()->random_seed());
    SCOPED_TRACE("seed = " + std::to_string(seed));
    std::mt19937 rng(seed);
    auto rand = [&rng](int lo, int hi) {
        return std::uniform_int_distribution<int>(lo, hi)(rng);
    };
    for (int i = 0; i < 1e6; i++) {
        const int op = rand(1, 10);
        const auto id = static_cast<ob::OrderId>(rand(1, 32));
        const auto side = rand(0, 1) ? ob::Side::Buy : ob::Side::Sell;
        const auto price = static_cast<ob::Price>(rand(20, 30));
        const auto qty = static_cast<ob::Quantity>(rand(0, 10));
        const auto new_id = static_cast<ob::OrderId>(rand(1, 32));
        if (op < 5) {
            ASSERT_EQ(book.add_order(side, id, price, qty), ref_book.add_order(side, id, price, qty));
        } else if (op < 7) {
            ASSERT_EQ(book.cancel_order(id), ref_book.cancel_order(id));
        } else if (op < 9) {
            ASSERT_EQ(book.execute_order(id, qty), ref_book.execute_order(id, qty));
        } else {
            ASSERT_EQ(book.replace_order(id, new_id, price, qty), ref_book.replace_order(id, new_id, price, qty));
        }
        ASSERT_EQ(book.get_bbo(), ref_book.get_bbo());
        ASSERT_EQ(book.get_orders(side, price), ref_book.get_orders(side, price));
    }
}