// A baseline book with a similar architecture as OrderBook for benchmarking
// Follows same interface as OrderBook

#pragma once

#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <map>
#include <vector>
#include <functional>
#include <list>
#include <unordered_map>
#include <iterator>
#include <ob/types.hpp>

namespace ob {

template <std::size_t N>
class BaselineBook {
public:
    BaselineBook() {
        orders.reserve(N);
    }

    bool add_order(Side side, OrderId order_id, Price price, Quantity qty) {
        if (qty == 0 || orders.size() >= N || orders.contains(order_id)) return false;
        if (side == Side::Buy) return add_order_(bids, side, order_id, price, qty);
        else return add_order_(asks, side, order_id, price, qty);
    }

    bool cancel_order(OrderId order_id) {
        auto it = orders.find(order_id);
        if (it == orders.end()) return false;
        OrderIter node = it->second;
        orders.erase(it);
        if (node->side == Side::Buy) return cancel_order_(bids, node);
        else return cancel_order_(asks, node);
    }

    ExecutionFill execute_order(OrderId order_id, Quantity qty) {
        auto it = orders.find(order_id);
        if (qty == 0 || it == orders.end()) return ExecutionFill{};
        OrderIter node = it->second;
        if (node->side == Side::Buy) return execute_order_(bids, qty, Side::Sell, node, it);
        else return execute_order_(asks, qty, Side::Buy, node, it);
    }

    bool replace_order(OrderId old_order_id, OrderId new_order_id, Price new_price, Quantity new_qty) {
        if (new_qty == 0) return false;
        auto it = orders.find(old_order_id);
        if (it == orders.end()) return false;
        if (new_order_id != old_order_id && orders.contains(new_order_id)) return false;
        OrderIter node = it->second;
        Side side = node->side;
        orders.erase(it);
        bool flag =  (node->side == Side::Buy) ? cancel_order_(bids, node)
                                                : cancel_order_(asks, node);
        if (!flag) return false;
        return add_order(side, new_order_id, new_price, new_qty);
    }

    BBO get_bbo() const {
        BBO bbo{};
        if (!bids.empty()) {
            const PriceLevel& level = bids.begin()->second;
            bbo.bid_price = level.price;
            bbo.bid_qty = level.qty;
        }
        if (!asks.empty()) {
            const PriceLevel& level = asks.begin()->second;
            bbo.offer_price = level.price;
            bbo.offer_qty = level.qty;
        }
        return bbo;
    }

    std::vector<OrderId> get_orders(Side side, Price price) {
        std::vector<OrderId> res;
        if (side == Side::Buy) get_orders_(bids, price, res);
        else get_orders_(asks, price, res);
        return res; 
    }

private:

    struct OrderNode {
        OrderId order_id{};
        Price price{};
        Quantity qty{};
        Side side{};
    };

    struct PriceLevel {
        Price price{};
        Quantity qty{};
        std::list<OrderNode> orders{};
    };

    using OrderIter = std::list<OrderNode>::iterator;

    std::map<Price, PriceLevel, std::greater<Price>> bids;
    std::map<Price, PriceLevel, std::less<Price>> asks;
    std::unordered_map<OrderId, OrderIter> orders;

    template <typename T>
    bool add_order_(T& tree, Side side, OrderId order_id, Price price, Quantity qty) {
        PriceLevel& level = tree.try_emplace(price, PriceLevel{price, 0, {}}).first->second;
        level.orders.push_back({order_id, price, qty, side});
        level.qty += qty;
        orders[order_id] = std::prev(level.orders.end());
        return true;
    }

    template <typename T>
    bool cancel_order_(T& tree, OrderIter node) {
        auto it = tree.find(node->price);
        if (it == tree.end()) return false;
        PriceLevel& level = it->second;
        level.qty -= node->qty;
        level.orders.erase(node);
        if (level.orders.empty()) tree.erase(it);
        return true;
    }

    template <typename T, typename I>
    ExecutionFill execute_order_(T& tree, Quantity qty, Side aggr,
                                    OrderIter node, I order_iter) {
        auto it = tree.find(node->price);
        if (it == tree.end()) return ExecutionFill{};
        PriceLevel& level = it->second;
        Quantity exec = std::min(node->qty, qty);
        level.qty -= exec;
        node->qty -= exec;
        ExecutionFill res{level.price, exec, aggr};
        if (node->qty == 0) {
            cancel_order_(tree, node);
            orders.erase(order_iter);
        }
        return res;
    }

    template <typename T>
    void get_orders_(T& tree, Price price, std::vector<OrderId>& res) {
        auto it = tree.find(price);
        if (it == tree.end()) return;
        for (const auto& order: it->second.orders) {
            res.emplace_back(order.order_id);
        }
    }
};

}