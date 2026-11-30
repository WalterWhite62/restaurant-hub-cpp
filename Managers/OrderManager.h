#pragma once
#include <iostream>

#include <string>
#include "../DataStructures/DoublyLinkedList.h"
#include "../DataStructures/Queue.h"
#include "../DataStructures/Stack.h"
#include "../Models/Order.h"
#include "../Models/MenuItem.h"

class OrderManager {
private:
    enum class ActionType { ADD, REMOVE };

    // one undoable step while building an order
    struct Action {
        ActionType type;
        MenuItem item;
        int quantity;
    };

    DoublyLinkedList<Order> activeOrders;   // submitted orders that are not paid yet
    Queue<int> kitchenQueue;                // order ids waiting for the kitchen
    Stack<Action> undoStack;
    Stack<Action> redoStack;
    Order draft;                            // the order the waiter is building right now
    bool hasDraft;
    int nextOrderId;

    static void clearStack(Stack<Action>& s) {
        while (!s.isEmpty()) s.pop();
    }

    // position of an order in the active list, or -1
    int indexOf(int orderId) {
        for (int i = 0; i < activeOrders.size(); i++) {
            if (activeOrders.at(i).getId() == orderId) return i;
        }
        return -1;
    }

public:
    OrderManager() : hasDraft(false), nextOrderId(101) {}

    // copying would share raw pointers inside the data structures, so it is blocked
    OrderManager(const OrderManager&) = delete;
    OrderManager& operator=(const OrderManager&) = delete;

    // ---------- building an order (undo / redo) ----------

    int startOrder(int tableNumber) {
        draft = Order(nextOrderId++, tableNumber);
        hasDraft = true;
        clearStack(undoStack);
        clearStack(redoStack);
        return draft.getId();
    }

    bool addToDraft(const MenuItem& item, int qty = 1) {
        if (!hasDraft || qty < 1) return false;
        draft.addItem(item, qty);
        undoStack.push(Action{ ActionType::ADD, item, qty });
        clearStack(redoStack);               // a new action ends the redo history
        return true;
    }

    bool removeFromDraft(int menuItemId, int qty = 1) {
        if (!hasDraft || qty < 1) return false;
        for (const OrderItem& line : draft.getItems()) {
            if (line.menuItemId == menuItemId) {
                // copy what we need before the line is changed or erased
                int removed = (qty < line.quantity) ? qty : line.quantity;
                MenuItem item(line.menuItemId, line.name, "", line.price);
                draft.removeItem(menuItemId, removed);
                undoStack.push(Action{ ActionType::REMOVE, item, removed });
                clearStack(redoStack);
                return true;
            }
        }
        return false;
    }

    bool undo() {
        if (!hasDraft || undoStack.isEmpty()) return false;
        Action a = undoStack.pop();
        if (a.type == ActionType::ADD) draft.removeItem(a.item.id, a.quantity);
        else                           draft.addItem(a.item, a.quantity);
        redoStack.push(a);
        return true;
    }

    bool redo() {
        if (!hasDraft || redoStack.isEmpty()) return false;
        Action a = redoStack.pop();
        if (a.type == ActionType::ADD) draft.addItem(a.item, a.quantity);
        else                           draft.removeItem(a.item.id, a.quantity);
        undoStack.push(a);
        return true;
    }

    const Order& currentDraft() const { return draft; }
    bool hasDraftOrder() const { return hasDraft; }

    // send the draft to the kitchen; returns the order id, or -1 if there is nothing to send
    int submitOrder() {
        if (!hasDraft || draft.isEmpty()) return -1;
        draft.setStatus(OrderStatus::PENDING);
        activeOrders.pushBack(draft);
        kitchenQueue.enqueue(draft.getId());
        int id = draft.getId();
        hasDraft = false;
        clearStack(undoStack);
        clearStack(redoStack);
        return id;
    }

    // ---------- kitchen (queue) ----------

    // take the next waiting order, mark it as preparing, return its id (-1 if none)
    int startNextInKitchen() {
        while (!kitchenQueue.isEmpty()) {
            int id = kitchenQueue.dequeue();
            int index = indexOf(id);
            if (index != -1) {                    // skip orders that were cancelled
                activeOrders.at(index).setStatus(OrderStatus::PREPARING);
                return id;
            }
        }
        return -1;
    }

    bool markReady(int orderId) {
        Order* order = getOrder(orderId);
        if (order == nullptr || order->getStatus() != OrderStatus::PREPARING) return false;
        order->setStatus(OrderStatus::READY);
        return true;
    }

    int kitchenQueueSize() const { return kitchenQueue.size(); }

    // ---------- active orders (doubly linked list) ----------

    // returns nullptr if not found; use the pointer right away, since the list can change
    Order* getOrder(int orderId) {
        int index = indexOf(orderId);
        return (index == -1) ? nullptr : &activeOrders.at(index);
    }

    // take an order out of the active list (a cancellation, or after payment)
    bool removeOrder(int orderId, Order& removedOrder) {
        int index = indexOf(orderId);
        if (index == -1) return false;
        removedOrder = activeOrders.removeAt(index);
        return true;
    }

    int activeCount() const { return activeOrders.size(); }

    void printActive() {
        for (int i = 0; i < activeOrders.size(); i++) {
            std::cout << activeOrders.at(i) << std::endl;
        }
    }
    // ---------- for saving and loading ----------

    // every active order, in the order they were submitted
    std::vector<Order> allActiveOrders() {
        std::vector<Order> result;
        for (int i = 0; i < activeOrders.size(); i++) {
            result.push_back(activeOrders.at(i));
        }
        return result;
    }

    int nextOrderIdValue() const { return nextOrderId; }

    // put a saved order back; pending orders rejoin the kitchen queue in saved order
    bool loadActiveOrder(const Order& order) {
        if (order.isEmpty() || indexOf(order.getId()) != -1) return false;
        activeOrders.pushBack(order);
        if (order.getStatus() == OrderStatus::PENDING) {
            kitchenQueue.enqueue(order.getId());
        }
        if (order.getId() >= nextOrderId) nextOrderId = order.getId() + 1;
        return true;
    }

    // make sure new ids continue after the saved ones
    void reserveOrderIds(int next) {
        if (next > nextOrderId) nextOrderId = next;
    }
};