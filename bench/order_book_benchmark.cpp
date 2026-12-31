#include <benchmark/benchmark.h>
#include <ob/order_book.hpp>
#include <ob/baseline_book.hpp>

#include <cstddef>
#include <vector>
#include <random>
#include <cstdlib>
#include <algorithm>


constexpr std::size_t N = 1e5;
constexpr std::size_t batch_size = 1e3;
constexpr int reps = 10;
constexpr double min_time = 0.1;

template <typename T>
class Bench {
public:
    T book;

    Bench(const benchmark::State& state) 
        : ids(static_cast<std::size_t>(state.range(0))),
          prices(ids.size()),
          sides(ids.size()) {
        randomise();
        for (std::size_t i = 0; i < ids.size(); i++) {
            add(i);
        }
    }

    void randomise() {
        std::uniform_int_distribution<ob::Price> price(100, 200);
        std::shuffle(ids.begin(), ids.end(), rng);
        for (auto& i: prices) i = price(rng);
        for (auto &i: sides) {
            i = std::uniform_int_distribution<int>(0,1)(rng) ? ob::Side::Buy : ob::Side::Sell;
        }
    }

    void add(std::size_t i) {
        ids[i] = next_id++;
        if (!book.add_order(sides[i], ids[i], prices[i], 1e9)) std::abort();
    }

    void cancel(std::size_t i) {
        if (!book.cancel_order(ids[i])) std::abort();
    }

    void replace(std::size_t i) {
        const ob::OrderId old_id = ids[i];
        ids[i] = next_id++;
        if (!book.replace_order(old_id, ids[i], prices[i], 1e9)) std::abort();
    }

    void execute(std::size_t i) {
        if (!book.execute_order(ids[i], 1).valid) std::abort();
    }

private:
    std::vector<ob::OrderId> ids;
    std::vector<ob::Price> prices;
    std::vector<ob::Side> sides;
    ob::OrderId next_id = 1;
    std::mt19937 rng{42};
};

void report_per_op(benchmark::State& state) {
    state.counters["per_op"] = benchmark::Counter(batch_size, 
        benchmark::Counter::kIsIterationInvariantRate | benchmark::Counter::kInvert);
}

template <typename T>
static void BM_Add(benchmark::State& state) {
    Bench<T> b(state);
    for (auto _: state) {
        state.PauseTiming();
        b.randomise();
        for (std::size_t i = 0; i < batch_size; i++) b.cancel(i);
        state.ResumeTiming();
        for (std::size_t i = 0; i < batch_size; i++) b.add(i);
    }
    report_per_op(state);
}

template <typename T>
static void BM_Cancel(benchmark::State& state) {
    Bench<T> b(state);
    for (auto _: state) {
        state.PauseTiming();
        b.randomise();
        state.ResumeTiming();
        for (std::size_t i = 0; i < batch_size; i++) b.cancel(i);
        state.PauseTiming();
        for (std::size_t i = 0; i < batch_size; i++) b.add(i);
        state.ResumeTiming();
    }
    report_per_op(state);
}

template <typename T>
static void BM_Replace(benchmark::State& state) {
    Bench<T> b(state);
    for (auto _: state) {
        state.PauseTiming();
        b.randomise();
        state.ResumeTiming();
        for (std::size_t i = 0; i < batch_size; i++) b.replace(i);
    }
    report_per_op(state);
}

template <typename T>
static void BM_Execute(benchmark::State& state) {
    Bench<T> b(state);
    for (auto _: state) {
        state.PauseTiming();
        b.randomise();
        state.ResumeTiming();
        for (std::size_t i = 0; i < batch_size; i++) b.execute(i);
    }
    report_per_op(state);
}

template <typename T>
static void BM_GetBBO(benchmark::State& state) {
    Bench<T> b(state);
    for (auto _: state) {
        benchmark::DoNotOptimize(b.book.get_bbo());
    }
}

using Book = ob::OrderBook<N>;
using BaseBook = ob::BaselineBook<N>;

constexpr auto config = [](auto* b) {
    b->Arg(1e4)->Arg(1e5)->MinTime(min_time)->UseRealTime()->Repetitions(reps)->ReportAggregatesOnly();
};

BENCHMARK(BM_Add<Book>)->Apply(config);
BENCHMARK(BM_Add<BaseBook>)->Apply(config);

BENCHMARK(BM_Cancel<Book>)->Apply(config);
BENCHMARK(BM_Cancel<BaseBook>)->Apply(config);

BENCHMARK(BM_Replace<Book>)->Apply(config);
BENCHMARK(BM_Replace<BaseBook>)->Apply(config);

BENCHMARK(BM_Execute<Book>)->Apply(config);
BENCHMARK(BM_Execute<BaseBook>)->Apply(config);

BENCHMARK(BM_GetBBO<Book>)->Apply(config);
BENCHMARK(BM_GetBBO<BaseBook>)->Apply(config);