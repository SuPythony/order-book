#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <functional>
#include <algorithm>
#include <ob/types.hpp>
#include <ob/object_pool.hpp>
#include <btree/map.h>
#include <vector>
#include <memory>

namespace ob {

template <std::size_t N>
class OrderBook {
public:
    OrderBook() {
        orders.reserve(N);
    }

    /*
    * Adds an order to the order book.
    * Returns false when order_id already exists
    * or unable to allocate on the object pool.
    */
    bool add_order(Side side, OrderId order_id, Price price, Quantity qty) {
        if (qty == 0 || orders.contains(order_id)) return false;
        if (side == Side::Buy) return add_order_(bids, side, order_id, price, qty);
        else return add_order_(asks, side, order_id, price, qty);
    }

    /*
    * Cancels an order by removing it from the order book.
    * Returns false when order_id not present.
    */
    bool cancel_order(OrderId order_id) {
        auto it = orders.find(order_id);
        if (it == orders.end()) return false;
        auto node_handle = it->second;
        OrderNode* node = (*pool).deref(node_handle);
        orders.erase(it);
        if (node->side == Side::Buy) return cancel_order_(bids, node, node_handle);
        else return cancel_order_(asks, node, node_handle);
    }

    /*
    * Executes <= qty volume of the order.
    * Deletes the order from the order book
    * if volume drops to zero on execution.
    * Returns an invalid ExecutionFill when order_id not present.
    */
    ExecutionFill execute_order(OrderId order_id, Quantity qty) {
        auto it = orders.find(order_id);
        if (qty == 0 || it == orders.end()) return ExecutionFill{};
        auto node_handle = it->second;
        OrderNode* node = (*pool).deref(node_handle);
        if (node->side == Side::Buy) return execute_order_(bids, qty, Side::Sell, node, node_handle, it);
        else return execute_order_(asks, qty, Side::Buy, node, node_handle, it);
    }

    /*
    * Removes the order with old_order_id, adds an order with new_order_id.
    * Returns false when old_order_id does not exist,
    * new_order_id already exists or
    * an issue occurs during cancellation/addition.
    */
    bool replace_order(OrderId old_order_id, OrderId new_order_id, Price new_price, Quantity new_qty) {
        if (new_qty == 0) return false;
        auto it = orders.find(old_order_id);
        if (it == orders.end()) return false;
        if (new_order_id != old_order_id && orders.contains(new_order_id)) return false;
        auto node_handle = it->second;
        OrderNode* node = (*pool).deref(node_handle);
        Side side = node->side;
        orders.erase(it);
        bool flag =  (node->side == Side::Buy) ? cancel_order_(bids, node, node_handle)
                                                : cancel_order_(asks, node, node_handle);
        if (!flag) return false;
        return add_order(side, new_order_id, new_price, new_qty);
    }

    /*
    * Returns the best bid and offer
    */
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

    /*
    * Probe function that returns order IDs 
    * at a particular price in FIFO order.
    */
    std::vector<OrderId> get_orders(Side side, Price price) {
        std::vector<OrderId> res;
        if (side == Side::Buy) get_orders_(bids, price, res);
        else get_orders_(asks, price, res);
        return res; 
    }


private:
    using handle_t = Handle;

    // price level doubly linked list
    struct OrderNode {
        OrderId order_id{};
        Price price{};
        Quantity qty{};
        Side side{};
        handle_t prev{};
        handle_t next{};
    };

    struct PriceLevel {
        Price price{};
        Quantity qty{};
        handle_t head{};
        handle_t tail{}; // tail stores latest order
    };

    using pool_t = ObjectPool<OrderNode, N>;

    std::unique_ptr<pool_t> pool = std::make_unique<pool_t>();
    btree::map<Price, PriceLevel, std::greater<Price>> bids;
    btree::map<Price, PriceLevel, std::less<Price>> asks;
    std::unordered_map<OrderId, handle_t> orders;

    template <typename T>
    bool add_order_(T& tree, Side side, OrderId order_id, Price price, Quantity qty) {
        auto new_node = (*pool).allocate();
        if (!new_node.valid()) return false;
        PriceLevel& level = tree.try_emplace(price, PriceLevel{price, 0, {}, {}}).first->second;
        *(*pool).deref(new_node) = {order_id, price, qty, side, {}, {}};
        if (level.tail.valid()) {
            (*pool).deref(new_node)->prev = level.tail;
            (*pool).deref(level.tail)->next = new_node;
            level.tail = new_node;
        } else {
            level.head = new_node;
            level.tail = new_node;
        }
        level.qty += qty;
        orders[order_id] = new_node;
        return true;
    }

    template <typename T>
    bool cancel_order_(T& tree, OrderNode* node, handle_t node_handle) {
        auto it = tree.find(node->price);
        if (it == tree.end()) return false;
        PriceLevel& level = it->second;
        if (node->prev.valid()) {
            (*pool).deref(node->prev)->next = node->next;
        } else {
            level.head = node->next;
        }
        if (node->next.valid()) {
            (*pool).deref(node->next)->prev = node->prev;
        } else {
            level.tail = node->prev;
        }
        level.qty -= node->qty;
        if (!(*pool).release(node_handle)) return false;
        if (!level.head.valid()) tree.erase(it);
        return true;
    }

    template <typename T, typename I>
    ExecutionFill execute_order_(T& tree, Quantity qty, Side aggr,
                                    OrderNode* node, handle_t node_handle, I order_iter) {
        auto it = tree.find(node->price);
        if (it == tree.end()) return ExecutionFill{};
        PriceLevel& level = it->second;
        Quantity exec = std::min(node->qty, qty);
        level.qty -= exec;
        node->qty -= exec;
        ExecutionFill res{level.price, exec, aggr};
        if (node->qty == 0) {
            cancel_order_(tree, node, node_handle);
            orders.erase(order_iter);
        }
        return res;
    }

    template <typename T>
    void get_orders_(T& tree, Price price, std::vector<OrderId>& res) {
        auto it = tree.find(price);
        if (it == tree.end()) return;
        handle_t cur = it->second.head;
        while (cur.valid()) {
            OrderNode* node = (*pool).deref(cur);
            res.emplace_back(node->order_id);
            cur = node->next;
        }
    }
};

}