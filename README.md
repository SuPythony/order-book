# Order Book

A limit order book written in C++20 with a full test suite. It can be used as a header-only library.

The design is based on an order book I built during the Tinkercademy X Jump Trading Bootcamp held in the summer of 2026.

My aim with this project was to learn Google Test and Benchmark while developing a full project from scratch. The order book is not yet complete. Some things left to do:

- A pre-allocated linear-probed hash table instead of the unordered_map
- ITCH message parsing and replay
- A matching engine incorporating the book
- Measuring latency percentiles

## Architecture

For each side of the book, a B-tree map is used with prices as the keys. At each price level a doubly-linked list of orders is there. Each order node in the list has a unique order ID. An unordered_map is used to directly obtain the node for a particular order ID without having to search the tree. Price priority is maintained as the B-tree is sorted descending for the buy orders (bids) and sorted ascending for the sell orders (asks). Time priority is maintained through the linked list, where each new order is added to the back of the list and the highest priority order is the one at the front.

All the order nodes are obtained from a pre-allocated pool of nodes. The pool works by using a free list to assign nodes. It uses generation counts to safely maintain the handles to the nodes. Whenever a node is released, its generation is incremented, which invalidates any other existing handles to that node, allowing detection of stale handles. Usage of the pool eliminates any heap allocations on the hot-path (except those made by the B-tree and unordered_map).

## Benchmarks

Benchmarked against a simple reference order book that uses the standard library map.

Median time per operation:

| Operation        | OrderBook (10k) | Reference (10k) | Speedup | OrderBook (100k) | Reference (100k) | Speedup    |
| ---------------- | --------------- | --------------- | ------- | ---------------- | ---------------- | ---------- |
| Add              | 48 ns           | 43 ns           | 0.9x    | 76 ns            | 66 ns            | 0.9x       |
| Cancel           | 56 ns           | 104 ns          | 1.8x    | 116 ns           | 237 ns           | 2.0x       |
| Replace          | 112 ns          | 271 ns          | 2.4x    | 215 ns           | 475 ns           | 2.2x       |
| Execute          | 42 ns           | 109 ns          | 2.6x    | 67 ns            | 220 ns           | 3.3x       |
| Best Bid & Offer | 0.87 ns         | 60.00 μs        | 69,000x | 0.88 ns          | 1.00 ms          | 1,140,000x |

Benchmarks were ran on an Intel Core Ultra 7 258V, Windows 11, GCC 16.1.0, Release build.

Time measured is real time (as CPU time on Windows is very noisy) over 10 repetitions.

Speedup calculated as `Reference time / OrderBook time`. 10k and 100k are the number of live orders in the order book.

Raw results: [bench/results.json](bench/results.json)

### Observations

- Add is ~15% slower than the reference book due to additional book-keeping needed for the price levels and linked list. This is what makes best bid & offer significantly faster.

- Cancel, Replace and Execute are 2-3x faster as orders are found directly through a hash map instead of searching the whole tree.

- Best Bid & Offer is so significantly faster as the order book directly reads the first price level, whereas the reference book has to scan through each order.

## Building

Requires CMake 3.20+, Git, Ninja or Make, GCC or Clang with C++20 support.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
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
