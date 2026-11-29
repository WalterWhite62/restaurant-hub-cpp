#pragma once
#include <iostream>
#include "../DataStructures/Stack.h"
#include "../Models/Order.h"
#include "../Models/Transaction.h"

class PaymentManager {
private:
    Stack<Transaction> history;   // the newest payment is on top
    double revenue;
    int paymentCount;

public:
    PaymentManager() : revenue(0.0), paymentCount(0) {}

    PaymentManager(const PaymentManager&) = delete;
    PaymentManager& operator=(const PaymentManager&) = delete;

    // what the customer owes: subtotal, 10% tax and total (nothing paid yet)
    static Transaction billFor(const Order& order) {
        return Transaction(order.getId(), order.getTableNumber(), order.subtotal(), 0.0);
    }

    // returns false if the order is not ready or the amount is too small
    bool pay(const Order& order, double amountPaid, Transaction& receipt) {
        if (order.getStatus() != OrderStatus::READY) return false;
        Transaction t(order.getId(), order.getTableNumber(), order.subtotal(), amountPaid);
        if (!t.isPaidInFull()) return false;
        history.push(t);
        revenue += t.total;
        paymentCount++;
        receipt = t;
        return true;
    }

    // print newest first; the stack has no way to look inside, so pop into a second stack and back
    void printHistory() {
        Stack<Transaction> temp;
        while (!history.isEmpty()) {
            Transaction t = history.pop();
            std::cout << t << std::endl;
            temp.push(t);
        }
        while (!temp.isEmpty()) {
            history.push(temp.pop());
        }
    }

    double totalRevenue() const { return revenue; }
    int count() const { return paymentCount; }
};