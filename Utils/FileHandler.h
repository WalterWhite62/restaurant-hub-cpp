#pragma once
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cstdio>
#include <direct.h>
#include "../Managers/MenuManager.h"
#include "../Managers/AuthManager.h"
#include "../Managers/OrderManager.h"
#include "../Managers/WaitlistManager.h"
#include "../Managers/PaymentManager.h"

namespace FileHandler {

    inline void ensureDataDir() {
        _mkdir("data");   // does nothing if the folder already exists
    }

    // the '|' character separates fields, so it must not appear inside one
    inline std::string clean(std::string text) {
        for (char& c : text) {
            if (c == '|' || c == '\n' || c == '\r') c = ' ';
        }
        return text;
    }

    // ---------- shared helpers ----------

    inline std::vector<std::string> splitFields(const std::string& line) {
        std::vector<std::string> fields;
        std::stringstream stream(line);
        std::string field;
        while (std::getline(stream, field, '|')) {
            fields.push_back(field);
        }
        return fields;
    }

    inline bool statusFromString(const std::string& text, OrderStatus& status) {
        if (text == "Pending") { status = OrderStatus::PENDING;   return true; }
        if (text == "Preparing") { status = OrderStatus::PREPARING; return true; }
        if (text == "Ready") { status = OrderStatus::READY;     return true; }
        if (text == "Paid") { status = OrderStatus::PAID;      return true; }
        return false;
    }

    inline bool roleFromString(const std::string& text, Role& role) {
        if (text == "Admin") { role = Role::ADMIN;   return true; }
        if (text == "Waiter") { role = Role::WAITER;  return true; }
        if (text == "Chef") { role = Role::CHEF;    return true; }
        if (text == "Cashier") { role = Role::CASHIER; return true; }
        return false;
    }

    // ---------- menu ----------

    // saved format:
    //   RESTAURANTHUB_MENU 1
    //   <next id>
    //   id|name|category|price      (one line per item)
    inline bool saveMenu(MenuManager& menu) {
        ensureDataDir();
        const std::string finalName = "data/menu.dat";
        const std::string tempName = "data/menu.dat.tmp";

        {
            std::ofstream out(tempName.c_str());
            if (!out) return false;
            out << "RESTAURANTHUB_MENU 1\n";
            out << menu.nextIdValue() << "\n";
            out << std::fixed << std::setprecision(2);
            for (const MenuItem& item : menu.allItems()) {
                out << item.id << '|' << clean(item.name) << '|'
                    << clean(item.category) << '|' << item.price << '\n';
            }
            if (!out) return false;
        }   // the file is closed here, so everything is written

        std::remove(finalName.c_str());                         // Windows will not rename over an existing file
        return std::rename(tempName.c_str(), finalName.c_str()) == 0;
    }

    // returns false if there is no valid menu file (for example on the first run)
    inline bool loadMenu(MenuManager& menu, int& skippedLines) {
        skippedLines = 0;
        std::ifstream in("data/menu.dat");
        if (!in) return false;

        std::string header;
        std::getline(in, header);
        if (header != "RESTAURANTHUB_MENU 1") return false;

        std::string line;
        if (!std::getline(in, line)) return false;
        int nextId = 0;
        try { nextId = std::stoi(line); }
        catch (...) { return false; }

        while (std::getline(in, line)) {
            if (line.empty()) continue;
            std::stringstream fields(line);
            std::string idText, name, category, priceText;
            if (!std::getline(fields, idText, '|') ||
                !std::getline(fields, name, '|') ||
                !std::getline(fields, category, '|') ||
                !std::getline(fields, priceText)) {
                skippedLines++;
                continue;
            }
            try {
                int id = std::stoi(idText);
                double price = std::stod(priceText);
                if (id < 1 || price <= 0 || name.empty() || menu.getItem(id) != nullptr) {
                    skippedLines++;
                    continue;
                }
                menu.loadItem(MenuItem(id, name, category, price));
            }
            catch (...) {
                skippedLines++;   // a damaged line should not stop the rest from loading
            }
        }
        menu.reserveIds(nextId);
        return true;
    }

    // ---------- staff accounts ----------

    // saved format:
    //   RESTAURANTHUB_USERS 1
    //   username|password|Role      (one line per account)
    inline bool saveUsers(AuthManager& auth) {
        ensureDataDir();
        const std::string finalName = "data/users.dat";
        const std::string tempName = "data/users.dat.tmp";

        {
            std::ofstream out(tempName.c_str());
            if (!out) return false;
            out << "RESTAURANTHUB_USERS 1\n";
            for (const User& user : auth.allUsers()) {
                out << user.getUsername() << '|' << user.getPassword() << '|'
                    << roleToString(user.getRole()) << '\n';
            }
            if (!out) return false;
        }

        std::remove(finalName.c_str());
        return std::rename(tempName.c_str(), finalName.c_str()) == 0;
    }

    // returns false if there is no valid accounts file (for example on the first run)
    inline bool loadUsers(AuthManager& auth, int& skippedLines) {
        skippedLines = 0;
        std::ifstream in("data/users.dat");
        if (!in) return false;

        std::string header;
        std::getline(in, header);
        if (header != "RESTAURANTHUB_USERS 1") return false;

        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            std::stringstream fields(line);
            std::string username, password, roleText;
            Role role = Role::WAITER;
            if (!std::getline(fields, username, '|') ||
                !std::getline(fields, password, '|') ||
                !std::getline(fields, roleText) ||
                !roleFromString(roleText, role) ||
                !auth.addUser(username, password, role)) {
                skippedLines++;   // a damaged or duplicate line should not stop the rest
            }
        }
        return true;
    }

    // ---------- active orders ----------

    // saved format:
    //   RESTAURANTHUB_ORDERS 1
    //   <next order id>
    //   ORDER|id|table|Status
    //   ITEM|menuItemId|name|price|quantity      (one line per item of the order above)
    inline bool saveOrders(OrderManager& orders) {
        ensureDataDir();
        const std::string finalName = "data/orders.dat";
        const std::string tempName = "data/orders.dat.tmp";

        {
            std::ofstream out(tempName.c_str());
            if (!out) return false;
            out << "RESTAURANTHUB_ORDERS 1\n";
            out << orders.nextOrderIdValue() << "\n";
            out << std::fixed << std::setprecision(2);
            for (const Order& order : orders.allActiveOrders()) {
                out << "ORDER|" << order.getId() << '|' << order.getTableNumber() << '|'
                    << statusToString(order.getStatus()) << '\n';
                for (const OrderItem& line : order.getItems()) {
                    out << "ITEM|" << line.menuItemId << '|' << clean(line.name) << '|'
                        << line.price << '|' << line.quantity << '\n';
                }
            }
            if (!out) return false;
        }

        std::remove(finalName.c_str());
        return std::rename(tempName.c_str(), finalName.c_str()) == 0;
    }

    inline bool loadOrders(OrderManager& orders, int& skippedLines) {
        skippedLines = 0;
        std::ifstream in("data/orders.dat");
        if (!in) return false;

        std::string header;
        std::getline(in, header);
        if (header != "RESTAURANTHUB_ORDERS 1") return false;

        std::string line;
        if (!std::getline(in, line)) return false;
        int nextId = 0;
        try { nextId = std::stoi(line); }
        catch (...) { return false; }

        Order current;
        bool haveCurrent = false;

        // hand the order that was being read over to the manager
        auto finish = [&]() {
            if (haveCurrent && !orders.loadActiveOrder(current)) skippedLines++;
            haveCurrent = false;
            };

        while (std::getline(in, line)) {
            if (line.empty()) continue;
            std::vector<std::string> f = splitFields(line);
            try {
                if (f[0] == "ORDER" && f.size() == 4) {
                    finish();
                    OrderStatus status = OrderStatus::PENDING;
                    if (!statusFromString(f[3], status)) { skippedLines++; continue; }
                    current = Order(std::stoi(f[1]), std::stoi(f[2]));
                    current.setStatus(status);
                    haveCurrent = true;
                }
                else if (f[0] == "ITEM" && f.size() == 5 && haveCurrent) {
                    int menuId = std::stoi(f[1]);
                    double price = std::stod(f[3]);
                    int qty = std::stoi(f[4]);
                    if (qty < 1 || price < 0) { skippedLines++; continue; }
                    current.addItem(MenuItem(menuId, f[2], "", price), qty);
                }
                else {
                    skippedLines++;
                }
            }
            catch (...) {
                skippedLines++;   // a damaged line should not stop the rest from loading
            }
        }
        finish();
        orders.reserveOrderIds(nextId);
        return true;
    }

    // ---------- waitlist ----------

    // saved format:
    //   RESTAURANTHUB_WAITLIST 1
    //   name|party size      (front of the line first)
    inline bool saveWaitlist(WaitlistManager& waitlist) {
        ensureDataDir();
        const std::string finalName = "data/waitlist.dat";
        const std::string tempName = "data/waitlist.dat.tmp";

        {
            std::ofstream out(tempName.c_str());
            if (!out) return false;
            out << "RESTAURANTHUB_WAITLIST 1\n";
            for (const Customer& c : waitlist.allCustomers()) {
                out << clean(c.name) << '|' << c.partySize << '\n';
            }
            if (!out) return false;
        }

        std::remove(finalName.c_str());
        return std::rename(tempName.c_str(), finalName.c_str()) == 0;
    }

    inline bool loadWaitlist(WaitlistManager& waitlist, int& skippedLines) {
        skippedLines = 0;
        std::ifstream in("data/waitlist.dat");
        if (!in) return false;

        std::string header;
        std::getline(in, header);
        if (header != "RESTAURANTHUB_WAITLIST 1") return false;

        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            std::vector<std::string> f = splitFields(line);
            try {
                if (f.size() != 2 || !waitlist.addCustomer(f[0], std::stoi(f[1]))) {
                    skippedLines++;
                }
            }
            catch (...) {
                skippedLines++;
            }
        }
        return true;
    }

    // ---------- payment history ----------

    // saved format:
    //   RESTAURANTHUB_TRANSACTIONS 1
    //   orderId|table|subtotal|tax|total|amount paid|change      (oldest first)
    inline bool saveTransactions(PaymentManager& payments) {
        ensureDataDir();
        const std::string finalName = "data/transactions.dat";
        const std::string tempName = "data/transactions.dat.tmp";

        {
            std::ofstream out(tempName.c_str());
            if (!out) return false;
            out << "RESTAURANTHUB_TRANSACTIONS 1\n";
            out << std::fixed << std::setprecision(2);
            for (const Transaction& t : payments.allTransactions()) {
                out << t.orderId << '|' << t.tableNumber << '|' << t.subtotal << '|'
                    << t.tax << '|' << t.total << '|' << t.amountPaid << '|' << t.change << '\n';
            }
            if (!out) return false;
        }

        std::remove(finalName.c_str());
        return std::rename(tempName.c_str(), finalName.c_str()) == 0;
    }

    inline bool loadTransactions(PaymentManager& payments, int& skippedLines) {
        skippedLines = 0;
        std::ifstream in("data/transactions.dat");
        if (!in) return false;

        std::string header;
        std::getline(in, header);
        if (header != "RESTAURANTHUB_TRANSACTIONS 1") return false;

        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            std::vector<std::string> f = splitFields(line);
            try {
                if (f.size() != 7) { skippedLines++; continue; }
                Transaction t;
                t.orderId = std::stoi(f[0]);
                t.tableNumber = std::stoi(f[1]);
                t.subtotal = std::stod(f[2]);
                t.tax = std::stod(f[3]);
                t.total = std::stod(f[4]);
                t.amountPaid = std::stod(f[5]);
                t.change = std::stod(f[6]);
                if (t.total < 0) { skippedLines++; continue; }
                payments.loadTransaction(t);
            }
            catch (...) {
                skippedLines++;
            }
        }
        return true;
    }
}

