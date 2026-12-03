#pragma once
#include <iostream>
#include <iomanip>
#include <string>
#include "Utils/Database.h"

// Read-only reports. Each one is a single SQL query that the database answers,
// where without SQL we would write a loop over the data by hand.
namespace Reports {

    inline std::string fit(const std::string& text, size_t width) {
        return text.size() <= width ? text : text.substr(0, width - 1) + ".";
    }

    inline void rule(int width = 56) {
        std::cout << std::string(width, '-') << "\n";
    }

    // ---------- 1. summary ----------

    inline void summary(Database& db) {
        std::cout << "\nSUMMARY\n";
        rule();
        {
            Statement totals(db.handle(),
                "SELECT COUNT(*), COALESCE(SUM(total), 0), COALESCE(AVG(total), 0), COALESCE(MAX(total), 0) "
                "FROM payments");
            totals.step();
            int bills = totals.columnInt(0);
            if (bills == 0) {
                std::cout << "No payments yet.\n";
            }
            else {
                std::cout << "Bills paid:           " << bills << "\n"
                    << "Revenue (with tax):   " << totals.columnDouble(1) << "\n"
                    << "Average bill:         " << totals.columnDouble(2) << "\n"
                    << "Largest bill:         " << totals.columnDouble(3) << "\n";
            }
        }

        std::cout << "\nOrders by status:\n";
        Statement byStatus(db.handle(),
            "SELECT status, COUNT(*) FROM orders GROUP BY status ORDER BY status");
        bool any = false;
        while (byStatus.step()) {
            any = true;
            std::cout << "  " << std::left << std::setw(12) << byStatus.columnText(0)
                << std::right << byStatus.columnInt(1) << "\n";
        }
        if (!any) std::cout << "  (no orders yet)\n";
    }

    // ---------- 2. best sellers ----------

    inline void bestSellers(Database& db, int limit) {
        std::cout << "\nBEST SELLERS (paid orders, top " << limit << ")\n";
        rule();
        Statement s(db.handle(),
            "SELECT i.name, SUM(i.quantity) AS sold, SUM(i.quantity * i.price) AS revenue "
            "FROM order_items i JOIN orders o ON o.id = i.order_id "
            "WHERE o.status = 'Paid' "
            "GROUP BY i.menu_item_id, i.name "
            "ORDER BY sold DESC, revenue DESC "
            "LIMIT ?");
        s.bindInt(1, limit);

        std::cout << std::left << std::setw(5) << "#" << std::setw(24) << "Item"
            << std::right << std::setw(8) << "Sold" << std::setw(12) << "Revenue" << "\n";
        int rank = 0;
        while (s.step()) {
            rank++;
            std::cout << std::left << std::setw(5) << rank << std::setw(24) << fit(s.columnText(0), 22)
                << std::right << std::setw(8) << s.columnInt(1)
                << std::setw(12) << s.columnDouble(2) << "\n";
        }
        if (rank == 0) std::cout << "No paid orders yet.\n";
        else std::cout << "(revenue here is before tax)\n";
    }

    // ---------- 3. sales by category ----------

    inline void salesByCategory(Database& db) {
        std::cout << "\nSALES BY CATEGORY (paid orders)\n";
        rule();
        // LEFT JOIN keeps the sales of items that have since been removed from the menu
        Statement s(db.handle(),
            "SELECT COALESCE(m.category, '(removed items)') AS cat, "
            "       SUM(i.quantity) AS sold, SUM(i.quantity * i.price) AS revenue "
            "FROM order_items i "
            "JOIN orders o ON o.id = i.order_id "
            "LEFT JOIN menu_items m ON m.id = i.menu_item_id "
            "WHERE o.status = 'Paid' "
            "GROUP BY cat "
            "ORDER BY revenue DESC");

        std::cout << std::left << std::setw(24) << "Category"
            << std::right << std::setw(8) << "Sold" << std::setw(12) << "Revenue" << "\n";
        bool any = false;
        while (s.step()) {
            any = true;
            std::cout << std::left << std::setw(24) << fit(s.columnText(0), 22)
                << std::right << std::setw(8) << s.columnInt(1)
                << std::setw(12) << s.columnDouble(2) << "\n";
        }
        if (!any) std::cout << "No paid orders yet.\n";
    }

    // ---------- 4. revenue by day ----------

    inline void revenueByDay(Database& db, int days) {
        std::cout << "\nREVENUE BY DAY (latest " << days << " days with sales)\n";
        rule();
        Statement s(db.handle(),
            "SELECT date(paid_at) AS day, COUNT(*) AS bills, SUM(total) AS revenue "
            "FROM payments GROUP BY day ORDER BY day DESC LIMIT ?");
        s.bindInt(1, days);

        std::cout << std::left << std::setw(16) << "Day"
            << std::right << std::setw(8) << "Bills" << std::setw(14) << "Revenue" << "\n";
        bool any = false;
        while (s.step()) {
            any = true;
            std::cout << std::left << std::setw(16) << s.columnText(0)
                << std::right << std::setw(8) << s.columnInt(1)
                << std::setw(14) << s.columnDouble(2) << "\n";
        }
        if (!any) std::cout << "No payments yet.\n";
        else std::cout << "(revenue includes tax)\n";
    }

    // ---------- 5. busiest hours ----------

    inline void busiestHours(Database& db, int limit) {
        std::cout << "\nBUSIEST HOURS (by number of bills paid)\n";
        rule();
        Statement s(db.handle(),
            "SELECT strftime('%H', paid_at) AS hour, COUNT(*) AS bills, SUM(total) AS revenue "
            "FROM payments GROUP BY hour ORDER BY bills DESC, hour LIMIT ?");
        s.bindInt(1, limit);

        std::cout << std::left << std::setw(16) << "Hour"
            << std::right << std::setw(8) << "Bills" << std::setw(14) << "Revenue" << "\n";
        bool any = false;
        while (s.step()) {
            any = true;
            std::string hour = s.columnText(0);
            std::cout << std::left << std::setw(16) << (hour + ":00 - " + hour + ":59")
                << std::right << std::setw(8) << s.columnInt(1)
                << std::setw(14) << s.columnDouble(2) << "\n";
        }
        if (!any) std::cout << "No payments yet.\n";
    }

    // ---------- 6. look up one order ----------

    inline void lookupOrder(Database& db, int orderId) {
        Statement head(db.handle(),
            "SELECT o.table_number, o.status, o.created_at, p.paid_at, p.total, p.amount_paid, p.change_given "
            "FROM orders o LEFT JOIN payments p ON p.order_id = o.id "
            "WHERE o.id = ?");
        head.bindInt(1, orderId);

        if (!head.step()) {
            std::cout << "No order #" << orderId << " found.\n";
            return;
        }

        std::cout << "\nORDER #" << orderId << "\n";
        rule();
        std::cout << "Table:     " << head.columnInt(0) << "\n"
            << "Status:    " << head.columnText(1) << "\n"
            << "Created:   " << head.columnText(2) << "\n";
        std::string paidAt = head.columnText(3);     // empty if the order has not been paid
        if (!paidAt.empty()) {
            std::cout << "Paid at:   " << paidAt << "\n"
                << "Total:     " << head.columnDouble(4) << " (with tax)\n"
                << "Paid:      " << head.columnDouble(5)
                << "    Change: " << head.columnDouble(6) << "\n";
        }

        std::cout << "\nItems:\n";
        Statement items(db.handle(),
            "SELECT name, quantity, price FROM order_items WHERE order_id = ? ORDER BY rowid");
        items.bindInt(1, orderId);
        bool any = false;
        while (items.step()) {
            any = true;
            double price = items.columnDouble(2);
            int qty = items.columnInt(1);
            std::cout << "  " << qty << " x " << items.columnText(0)
                << " @ " << price << " = " << price * qty << "\n";
        }
        if (!any) std::cout << "  (no item details were stored for this order)\n";
    }
}

