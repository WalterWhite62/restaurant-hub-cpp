#pragma once
#include <iostream>
#include <string>
#include <vector>
#include "MenuItem.h"

enum class OrderStatus { PENDING, PREPARING, READY, PAID };

inline std::string statusToString(OrderStatus s) {
    switch (s) {
    case OrderStatus::PENDING:   return "Pending";
    case OrderStatus::PREPARING: return "Preparing";
    case OrderStatus::READY:     return "Ready";
    case OrderStatus::PAID:      return "Paid";
    }
    return "Unknown";
}

struct OrderItem {
    int menuItemId;
    std::string name;
    double price;
    int quantity;
};

class Order {
private:
    int id;
    int tableNumber;
    OrderStatus status;
    std::vector<OrderItem> items;

public:
    Order() : id(0), tableNumber(0), status(OrderStatus::PENDING) {}
    Order(int orderId, int table) : id(orderId), tableNumber(table), status(OrderStatus::PENDING) {}

    int getId() const { return id; }
    int getTableNumber() const { return tableNumber; }
    OrderStatus getStatus() const { return status; }
    void setStatus(OrderStatus s) { status = s; }
    const std::vector<OrderItem>& getItems() const { return items; }

    // add an item; if it is already in the order, increase its quantity
    void addItem(const MenuItem& item, int qty = 1) {
        for (OrderItem& line : items) {
            if (line.menuItemId == item.id) {
                line.quantity += qty;
                return;
            }
        }
        items.push_back(OrderItem{ item.id, item.name, item.price, qty });
    }

    // remove some or all of an item; returns false if the item is not in the order
    bool removeItem(int menuItemId, int qty = 1) {
        for (std::size_t i = 0; i < items.size(); i++) {
            if (items[i].menuItemId == menuItemId) {
                if (qty >= items[i].quantity) {
                    items.erase(items.begin() + i);
                }
                else {
                    items[i].quantity -= qty;
                }
                return true;
            }
        }
        return false;
    }

    double subtotal() const {
        double sum = 0.0;
        for (const OrderItem& line : items) {
            sum += line.price * line.quantity;
        }
        return sum;
    }

    int itemCount() const {
        int n = 0;
        for (const OrderItem& line : items) {
            n += line.quantity;
        }
        return n;
    }

    bool isEmpty() const { return items.empty(); }
};

inline std::ostream& operator<<(std::ostream& os, const Order& order) {
    os << "Order #" << order.getId()
        << " (Table " << order.getTableNumber()
        << ", " << statusToString(order.getStatus())
        << ", " << order.itemCount() << " items"
        << ", subtotal " << order.subtotal() << ")";
    return os;
}