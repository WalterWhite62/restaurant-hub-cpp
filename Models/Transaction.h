#pragma once
#include <iostream>

struct Transaction {
    int orderId;
    int tableNumber;
    double subtotal;
    double tax;
    double total;
    double amountPaid;
    double change;

    Transaction() : orderId(0), tableNumber(0), subtotal(0), tax(0), total(0), amountPaid(0), change(0) {}

    Transaction(int order, int table, double orderSubtotal, double paid, double taxRate = 0.10)
        : orderId(order), tableNumber(table), subtotal(orderSubtotal),
        tax(orderSubtotal* taxRate), total(orderSubtotal + orderSubtotal * taxRate),
        amountPaid(paid), change(paid - (orderSubtotal + orderSubtotal * taxRate)) {
    }

    bool isPaidInFull() const { return amountPaid >= total; }
};

inline std::ostream& operator<<(std::ostream& os, const Transaction& t) {
    os << "Order #" << t.orderId << " paid: total " << t.total
        << ", paid " << t.amountPaid << ", change " << t.change;
    return os;
}