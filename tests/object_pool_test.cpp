#include <gtest/gtest.h>
#include <ob/object_pool.hpp>
#include <cstddef>
#include <cstdint>
#include <unordered_set>

constexpr std::size_t N = 4;

using handle_t = ob::ObjectPool<int, N>::Handle;

class ObjectPoolTest: public testing::Test {
protected:
    ob::ObjectPool<int, N> pool;
};

TEST_F(ObjectPoolTest, AllocateReturnsValidHandle) {
    handle_t handle = pool.allocate();
    ASSERT_TRUE(handle.valid());
    ASSERT_NE(pool.deref(handle), nullptr);
}

TEST_F(ObjectPoolTest, AllocateFailsWhenFull) {
    for (std::size_t i = 0; i < N; i++) {
        handle_t handle = pool.allocate();
        ASSERT_TRUE(handle.valid());
    }
    handle_t handle = pool.allocate();
    ASSERT_FALSE(handle.valid());
}

TEST_F(ObjectPoolTest, AllocateAssignsDistinctIndices) {
    std::unordered_set<std::uint32_t> s;
    for (std::size_t i = 0; i < N; i++) {
        handle_t handle = pool.allocate();
        ASSERT_TRUE(handle.valid());
        s.insert(handle.index);
    }
    EXPECT_EQ(s.size(), N);
}

TEST_F(ObjectPoolTest, ReleaseFreesSlot) {
    for (std::size_t i = 0; i < N; i++) {
        handle_t handle = pool.allocate();
        ASSERT_TRUE(handle.valid());
        if (i == N - 1) ASSERT_TRUE(pool.release(handle));
    }
    handle_t handle = pool.allocate();
    ASSERT_TRUE(handle.valid());
}

TEST_F(ObjectPoolTest, ReleasedHandleRemainsReleased) {
    handle_t handle = pool.allocate();
    ASSERT_TRUE(handle.valid());
    std::uint32_t index = handle.index;
    ASSERT_TRUE(pool.release(handle));
    EXPECT_EQ(pool.deref(handle), nullptr);
    handle_t handle2 = pool.allocate(); // reuse same slot
    ASSERT_TRUE(handle2.valid());
    ASSERT_EQ(index, handle2.index);
    EXPECT_EQ(pool.deref(handle), nullptr);
    EXPECT_NE(pool.deref(handle2), nullptr);
}

TEST_F(ObjectPoolTest, DoubleReleaseIsSafe) {
    handle_t handle = pool.allocate();
    ASSERT_TRUE(handle.valid());
    ASSERT_TRUE(pool.release(handle));
    ASSERT_FALSE(pool.release(handle));
    EXPECT_EQ(pool.deref(handle), nullptr);
    std::unordered_set<std::uint32_t> s;
    for (std::size_t i = 0; i < N; i++) {
        handle_t h = pool.allocate();
        ASSERT_TRUE(h.valid());
        s.insert(h.index);
    }
    EXPECT_EQ(s.size(), N);
    handle_t handle2 = pool.allocate();
    ASSERT_FALSE(handle2.valid());
}

TEST_F(ObjectPoolTest, ReleasedSlotIsReset) {
    handle_t handle = pool.allocate();
    ASSERT_TRUE(handle.valid());
    std::uint32_t index = handle.index;
    ASSERT_NE(pool.deref(handle), nullptr);
    *pool.deref(handle) = 5;
    ASSERT_TRUE(pool.release(handle));
    EXPECT_EQ(pool.deref(handle), nullptr);
    handle = pool.allocate();
    ASSERT_TRUE(handle.valid());
    ASSERT_EQ(index, handle.index);
    ASSERT_NE(pool.deref(handle), nullptr);
    ASSERT_EQ(*pool.deref(handle), 0);
}

TEST_F(ObjectPoolTest, InvalidHandlesAreRejected) {
    handle_t h1{N, 0}, h2{0, 0}, h3{0, 1}, h4{N, 1};
    EXPECT_EQ(pool.deref(h1), nullptr);
    EXPECT_EQ(pool.deref(h2), nullptr);
    EXPECT_EQ(pool.deref(h3), nullptr);
    EXPECT_EQ(pool.deref(h4), nullptr);
    EXPECT_FALSE(pool.release(h1));
    EXPECT_FALSE(pool.release(h2));
    EXPECT_FALSE(pool.release(h3));
    EXPECT_FALSE(pool.release(h4));
}

TEST_F(ObjectPoolTest, InvalidGenerationOnAllocatedSlot) {
    handle_t handle = pool.allocate();
    ASSERT_TRUE(handle.valid());
    handle_t h2{handle.index, handle.generation + 1};
    handle_t h3{handle.index, handle.generation + 2};
    EXPECT_EQ(pool.deref(h2), nullptr);
    EXPECT_EQ(pool.deref(h3), nullptr);
    EXPECT_FALSE(pool.release(h2));
    EXPECT_FALSE(pool.release(h3));
    EXPECT_NE(pool.deref(handle), nullptr);
}