// Simple reference book for randomised testing and benchmarking
// Follows same interface as OrderBook

#pragma once

#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <map>
#include <vector>
#include <algorithm>
#include <ob/types.hpp>

namespace ob {

template <std::size_t N>
class ReferenceBook {
using SeqNo = std::uint64_t;

public:
    bool add_order(Side side, OrderId order_id, Price price, Quantity qty) {
        if (qty == 0 || orders.contains(order_id)) return false;
        if (orders.size() == N) return false;
        orders[order_id] = {order_id, price, qty, side, ++cur_seq}; 
        return true;
    }

    bool cancel_order(OrderId order_id) {
        return orders.erase(order_id) == 1;
    }

    ExecutionFill execute_order(OrderId order_id, Quantity qty) {
        if (qty == 0 || !orders.contains(order_id)) return ExecutionFill{};
        Order& order = orders.find(order_id)->second;
        const Quantity q = std::min(order.qty, qty);
        const ExecutionFill fill = {order.price, q, order.side == Side::Buy ? Side::Sell : Side::Buy};
        order.qty -= q;
        if (order.qty == 0) orders.erase(order_id);
        return fill;
    }

    bool replace_order(OrderId old_order_id, OrderId new_order_id, Price new_price, Quantity new_qty) {
        if (new_qty == 0 || !orders.contains(old_order_id)) return false;
        if (new_order_id != old_order_id && orders.contains(new_order_id)) return false;
        const Side side = orders[old_order_id].side;
        orders.erase(old_order_id);
        return add_order(side, new_order_id, new_price, new_qty);
    }

    BBO get_bbo() const {
        BBO bbo{};
        for (const auto& [id, order]: orders) {
            if (order.side == Side::Buy) {
                if (bbo.bid_qty == 0 || order.price > bbo.bid_price) {
                    bbo.bid_price = order.price;
                    bbo.bid_qty = order.qty;
                } else if (order.price == bbo.bid_price) {
                    bbo.bid_qty += order.qty;
                }
            } else {
                if (bbo.offer_qty == 0 || order.price < bbo.offer_price) {
                    bbo.offer_price = order.price;
                    bbo.offer_qty = order.qty;
                } else if (order.price == bbo.offer_price) {
                    bbo.offer_qty += order.qty;
                }
            }
        }
        return bbo;
    }

    std::vector<OrderId> get_orders(Side side, Price price) {
        std::vector<std::pair<SeqNo, OrderId>> o;
        for (const auto& [id, order]: orders) {
            if (order.side == side && order.price == price) {
                o.emplace_back(order.seq, id);
            }
        }
        std::sort(o.begin(), o.end());
        std::vector<OrderId> res;
        for (const auto& [seq, id]: o) res.push_back(id);
        return res;
    }

private:
    struct Order {
        OrderId order_id{};
        Price price{};
        Quantity qty{};
        Side side{};
        SeqNo seq{};
    };

    std::map<OrderId, Order> orders;
    SeqNo cur_seq = 0;
};

}