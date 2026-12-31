# Order Book

A limit order book written in C++20 with a full test suite. It can be used as a header-only library.

My aim with this project was to learn Google Test and Benchmark while developing a full project from scratch. The order book is not yet complete. Some things left to do:

- A pre-allocated linear-probed hash table instead of the unordered_map
- ITCH message parsing and replay
- A matching engine incorporating the book
- Measuring latency percentiles

## Architecture

For each side of the book, a B-tree map is used with prices as the keys. At each price level a doubly-linked list of orders is there. Each order node in the list has a unique order ID. An unordered_map is used to directly obtain the node for a particular order ID without having to search the tree. Price priority is maintained as the B-tree is sorted descending for the buy orders (bids) and sorted ascending for the sell orders (asks). Time priority is maintained through the linked list, where each new order is added to the back of the list and the highest priority order is the one at the front.

All the order nodes are obtained from a pre-allocated pool of nodes. The pool works by using a free list to assign nodes. It uses generation counts to safely maintain the handles to the nodes. Whenever a node is released, its generation is incremented, which invalidates any other existing handles to that node, allowing detection of stale handles. Usage of the pool eliminates any heap allocations on the hot-path (except those made by the B-tree and unordered_map).

## Benchmarks

Benchmarked against a baseline order book with the same architecture, but built using standard containers
(`std::map` instead of `btree::map`, `std::list` instead of an intrusive doubly linked list allocated from an object pool)

Median time per operation:

| Operation        | OrderBook (10k) | Baseline (10k) | Speedup | OrderBook (100k) | Baseline (100k) | Speedup |
| ---------------- | --------------- | -------------- | ------- | ---------------- | --------------- | ------- |
| Add              | 46 ns           | 64 ns          | 1.4x    | 73 ns            | 98 ns           | 1.3x    |
| Cancel           | 55 ns           | 65 ns          | 1.2x    | 112 ns           | 136 ns          | 1.2x    |
| Replace          | 109 ns          | 148 ns         | 1.4x    | 211 ns           | 289 ns          | 1.4x    |
| Execute          | 42 ns           | 42 ns          | 1.0x    | 63 ns            | 66 ns           | 1.0x    |
| Best Bid & Offer | 0.86 ns         | 0.86 ns        | 1.0x    | 0.86 ns          | 0.86 ns         | 1.0x    |

Benchmarks were run on an Intel Core Ultra 7 258V, Windows 11, GCC 16.1.0, Release build.

Time measured is real time (as CPU time on Windows is very noisy) over 10 repetitions.

Speedup calculated as `Baseline time / OrderBook time`. 10k and 100k are the number of live orders in the order book.

Raw results: [bench/results.json](bench/results.json)

### Observations

- Add, Cancel and Replace are 1.2-1.4x faster due to the object pool avoiding heap allocation and frees for the order nodes.

- Execute is almost the same in both books. It only looks up the price levels in the trees and doesn't create/delete orders. This suggests that the B-tree does not make much of a difference due to a low number of price levels (~100) used in the benchmark.

- Best Bid & Offer is the same as both books just read the first price level for each side.

## Tests

`ObjectPool`, `OrderBook` and `BaselineBook` have tests. Randomised testing is also done for both the `OrderBook` and `BaselineBook` against a simple std::map based `ReferenceBook`.

## Building

Requires CMake 3.20+, Git, Ninja or Make, GCC or Clang with C++20 support.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## Testing

```bash
ctest --test-dir build --output-on-failure
```

## Benchmarking

```bash
./build/bench/ob_benchmarks --benchmark_out=results.json --benchmark_out_format=json
```

## Usage

```cpp
#include <ob/order_book.hpp>

ob::OrderBook<1000> book; // holds up to 1000 live orders

book.add_order(ob::Side::Buy, 1, 100, 50); // side, order ID, price, quantity
book.add_order(ob::Side::Sell, 2, 101, 30);

book.execute_order(1, 20); // order ID, quantity
book.replace_order(2, 3, 102, 40); // old order ID, new order ID, price, quantity
book.cancel_order(3); // order ID

ob::BBO bbo = book.get_bbo();
```

With CMake, link the `ob` target:

```cmake
add_subdirectory(order-book)
target_link_libraries(your_target PRIVATE ob)
```

## Credits

- [Kronuz/btree](https://github.com/Kronuz/btree): B-tree map used for both sides of the book
- [GoogleTest](https://github.com/google/googletest) and [Google Benchmark](https://github.com/google/benchmark): testing and benchmarking
