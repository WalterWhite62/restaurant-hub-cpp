#pragma once
#include <string>
#include <cstdio>
#include "Database.h"
#include "FileHandler.h"

// All the SQL for the application lives here.
namespace DbStore {

    // ---------- small settings kept in the meta table ----------

    inline std::string getMeta(Database& db, const std::string& name, const std::string& fallback) {
        Statement s(db.handle(), "SELECT value FROM meta WHERE name = ?");
        s.bindText(1, name);
        return s.step() ? s.columnText(0) : fallback;
    }

    // inserts the setting, or updates it if it already exists (an "upsert")
    inline void setMeta(Database& db, const std::string& name, const std::string& value) {
        Statement s(db.handle(),
            "INSERT INTO meta (name, value) VALUES (?, ?) "
            "ON CONFLICT(name) DO UPDATE SET value = excluded.value");
        s.bindText(1, name).bindText(2, value);
        s.run();
    }

    // an old data file that has been imported is renamed, so it is never imported twice
    inline void retireOldFile(const std::string& path) {
        std::remove((path + ".imported").c_str());
        std::rename(path.c_str(), (path + ".imported").c_str());
    }

    // ---------- menu ----------

    inline int loadMenu(Database& db, MenuManager& menu) {
        int count = 0;
        {
            Statement s(db.handle(), "SELECT id, name, category, price FROM menu_items ORDER BY id");
            while (s.step()) {
                menu.loadItem(MenuItem(s.columnInt(0), s.columnText(1), s.columnText(2), s.columnDouble(3)));
                count++;
            }
        }
        try {
            menu.reserveIds(std::stoi(getMeta(db, "next_menu_id", "1")));
        }
        catch (...) {}
        return count;
    }

    // write the whole menu once, when the database is first filled; all or nothing
    inline void saveAllMenu(Database& db, MenuManager& menu) {
        DbTransaction tx(db);
        {
            Statement s(db.handle(), "INSERT INTO menu_items (id, name, category, price) VALUES (?, ?, ?, ?)");
            for (const MenuItem& item : menu.allItems()) {
                s.bindInt(1, item.id).bindText(2, item.name).bindText(3, item.category).bindDouble(4, item.price);
                s.run();
                s.reset();
            }
        }
        setMeta(db, "next_menu_id", std::to_string(menu.nextIdValue()));
        setMeta(db, "menu_initialized", "1");
        tx.commit();
    }

    // the new item and the next free id are saved together, so ids are never reused
    inline void insertMenuItem(Database& db, const MenuItem& item, int nextId) {
        DbTransaction tx(db);
        {
            Statement s(db.handle(), "INSERT INTO menu_items (id, name, category, price) VALUES (?, ?, ?, ?)");
            s.bindInt(1, item.id).bindText(2, item.name).bindText(3, item.category).bindDouble(4, item.price);
            s.run();
        }
        setMeta(db, "next_menu_id", std::to_string(nextId));
        tx.commit();
    }

    inline void updateMenuPrice(Database& db, int id, double price) {
        Statement s(db.handle(), "UPDATE menu_items SET price = ? WHERE id = ?");
        s.bindDouble(1, price).bindInt(2, id);
        s.run();
    }

    inline void deleteMenuItem(Database& db, int id) {
        Statement s(db.handle(), "DELETE FROM menu_items WHERE id = ?");
        s.bindInt(1, id);
        s.run();
    }

    // ---------- staff accounts ----------

    inline int loadUsers(Database& db, AuthManager& auth) {
        int count = 0;
        Statement s(db.handle(), "SELECT username, password, role FROM users ORDER BY username");
        while (s.step()) {
            Role role = Role::WAITER;
            if (FileHandler::roleFromString(s.columnText(2), role) &&
                auth.addUser(s.columnText(0), s.columnText(1), role)) {
                count++;
            }
        }
        return count;
    }

    inline void saveAllUsers(Database& db, AuthManager& auth) {
        DbTransaction tx(db);
        {
            Statement s(db.handle(), "INSERT INTO users (username, password, role) VALUES (?, ?, ?)");
            for (const User& user : auth.allUsers()) {
                s.bindText(1, user.getUsername()).bindText(2, user.getPassword())
                    .bindText(3, roleToString(user.getRole()));
                s.run();
                s.reset();
            }
        }
        setMeta(db, "users_initialized", "1");
        tx.commit();
    }

    inline void insertUser(Database& db, const User& user) {
        Statement s(db.handle(), "INSERT INTO users (username, password, role) VALUES (?, ?, ?)");
        s.bindText(1, user.getUsername()).bindText(2, user.getPassword())
            .bindText(3, roleToString(user.getRole()));
        s.run();
    }

    // ---------- orders ----------

    // the order row and its item rows; the caller provides the transaction
    inline void writeOrder(Database& db, const Order& order) {
        {
            Statement s(db.handle(), "INSERT INTO orders (id, table_number, status) VALUES (?, ?, ?)");
            s.bindInt(1, order.getId()).bindInt(2, order.getTableNumber())
                .bindText(3, statusToString(order.getStatus()));
            s.run();
        }
        Statement item(db.handle(),
            "INSERT INTO order_items (order_id, menu_item_id, name, price, quantity) "
            "VALUES (?, ?, ?, ?, ?)");
        for (const OrderItem& line : order.getItems()) {
            item.bindInt(1, order.getId()).bindInt(2, line.menuItemId).bindText(3, line.name)
                .bindDouble(4, line.price).bindInt(5, line.quantity);
            item.run();
            item.reset();
        }
    }

    // a newly submitted order and all its items are saved together
    inline void insertOrder(Database& db, const Order& order) {
        DbTransaction tx(db);
        writeOrder(db, order);
        tx.commit();
    }

    inline void updateOrderStatus(Database& db, int orderId, OrderStatus status) {
        Statement s(db.handle(), "UPDATE orders SET status = ? WHERE id = ?");
        s.bindText(1, statusToString(status)).bindInt(2, orderId);
        s.run();
    }

    // orders that are not paid yet, oldest first; pending ones rejoin the kitchen queue
    inline int loadActiveOrders(Database& db, OrderManager& orders) {
        int count = 0;
        {
            Statement list(db.handle(),
                "SELECT id, table_number, status FROM orders WHERE status <> 'Paid' ORDER BY id");
            Statement items(db.handle(),
                "SELECT menu_item_id, name, price, quantity FROM order_items "
                "WHERE order_id = ? ORDER BY rowid");
            while (list.step()) {
                int id = list.columnInt(0);
                OrderStatus status = OrderStatus::PENDING;
                if (!FileHandler::statusFromString(list.columnText(2), status)) continue;

                Order order(id, list.columnInt(1));
                order.setStatus(status);

                items.reset();
                items.bindInt(1, id);
                while (items.step()) {
                    order.addItem(MenuItem(items.columnInt(0), items.columnText(1), "", items.columnDouble(2)),
                        items.columnInt(3));
                }
                if (orders.loadActiveOrder(order)) count++;
            }
        }
        // new order ids continue after the largest one ever used, paid orders included
        Statement maxId(db.handle(), "SELECT COALESCE(MAX(id), 100) FROM orders");
        if (maxId.step()) orders.reserveOrderIds(maxId.columnInt(0) + 1);
        return count;
    }

    // ---------- payments ----------

    inline void writePayment(Database& db, const Transaction& t) {
        Statement s(db.handle(),
            "INSERT INTO payments (order_id, table_number, subtotal, tax, total, amount_paid, change_given) "
            "VALUES (?, ?, ?, ?, ?, ?, ?)");
        s.bindInt(1, t.orderId).bindInt(2, t.tableNumber).bindDouble(3, t.subtotal)
            .bindDouble(4, t.tax).bindDouble(5, t.total).bindDouble(6, t.amountPaid).bindDouble(7, t.change);
        s.run();
    }

    // the payment and the order's new status are saved together: both happen, or neither does
    inline void recordPayment(Database& db, const Transaction& t) {
        DbTransaction tx(db);
        writePayment(db, t);
        updateOrderStatus(db, t.orderId, OrderStatus::PAID);
        tx.commit();
    }

    // oldest first, so the newest ends up on top of the history stack
    inline int loadPayments(Database& db, PaymentManager& payments) {
        int count = 0;
        Statement s(db.handle(),
            "SELECT order_id, table_number, subtotal, tax, total, amount_paid, change_given "
            "FROM payments ORDER BY id");
        while (s.step()) {
            Transaction t;
            t.orderId = s.columnInt(0);
            t.tableNumber = s.columnInt(1);
            t.subtotal = s.columnDouble(2);
            t.tax = s.columnDouble(3);
            t.total = s.columnDouble(4);
            t.amountPaid = s.columnDouble(5);
            t.change = s.columnDouble(6);
            payments.loadTransaction(t);
            count++;
        }
        return count;
    }

    // ---------- waitlist ----------

    // replace the saved list with the current one; the caller provides the transaction
    inline void writeWaitlist(Database& db, WaitlistManager& waitlist) {
        db.exec("DELETE FROM waitlist");
        Statement s(db.handle(), "INSERT INTO waitlist (position, name, party_size) VALUES (?, ?, ?)");
        int position = 1;
        for (const Customer& c : waitlist.allCustomers()) {
            s.bindInt(1, position++).bindText(2, c.name).bindInt(3, c.partySize);
            s.run();
            s.reset();
        }
    }

    inline void saveWaitlist(Database& db, WaitlistManager& waitlist) {
        DbTransaction tx(db);
        writeWaitlist(db, waitlist);
        tx.commit();
    }

    inline int loadWaitlist(Database& db, WaitlistManager& waitlist) {
        int count = 0;
        Statement s(db.handle(), "SELECT name, party_size FROM waitlist ORDER BY position");
        while (s.step()) {
            if (waitlist.addCustomer(s.columnText(0), s.columnInt(1))) count++;
        }
        return count;
    }

    // ---------- one-time import of the old .dat files ----------

    // Everything is written in one transaction, so a failure leaves the database untouched.
    // Paid orders from the old system have no stored rows, so each imported payment gets a
    // placeholder "Paid" order, which keeps the foreign key from payments to orders valid.
    inline void importService(Database& db, OrderManager& orders, WaitlistManager& waitlist,
        PaymentManager& payments) {
        DbTransaction tx(db);

        for (const Order& order : orders.allActiveOrders()) {
            writeOrder(db, order);
        }

        {
            Statement placeholder(db.handle(),
                "INSERT OR IGNORE INTO orders (id, table_number, status) VALUES (?, ?, 'Paid')");
            for (const Transaction& t : payments.allTransactions()) {
                placeholder.bindInt(1, t.orderId).bindInt(2, t.tableNumber);
                placeholder.run();
                placeholder.reset();
                writePayment(db, t);
            }
        }

        writeWaitlist(db, waitlist);
        setMeta(db, "service_initialized", "1");
        tx.commit();
    }
}