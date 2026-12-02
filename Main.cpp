#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <cstdlib>
#include "Managers/MenuManager.h"
#include "Managers/OrderManager.h"
#include "Managers/WaitlistManager.h"
#include "Managers/PaymentManager.h"
#include "Managers/AuthManager.h"
#include "Utils/FileHandler.h"
#include "Utils/Database.h"
using namespace std;

// ---------- input helpers (so bad input doesn't crash the program) ----------

string readLine(const string& prompt) {
    cout << prompt;
    string line;
    if (!getline(cin, line)) exit(0);       // input closed
    return line;
}

int readInt(const string& prompt) {
    while (true) {
        string line = readLine(prompt);
        try {
            size_t used = 0;
            int value = stoi(line, &used);
            if (used == line.size()) return value;
        }
        catch (...) {}
        cout << "Please enter a whole number.\n";
    }
}

double readDouble(const string& prompt) {
    while (true) {
        string line = readLine(prompt);
        try {
            size_t used = 0;
            double value = stod(line, &used);
            if (used == line.size()) return value;
        }
        catch (...) {}
        cout << "Please enter a number.\n";
    }
}

void printOrderDetails(const Order& order) {
    cout << order << "\n";
    for (const OrderItem& line : order.getItems()) {
        cout << "   " << line.quantity << " x " << line.name
            << " @ " << line.price << " = " << line.price * line.quantity << "\n";
    }
}

void printMenu(MenuManager& menu) {
    if (menu.size() == 0) {
        cout << "The menu is empty.\n";
        return;
    }
    cout << "Menu (cheapest first):\n";
    menu.printByPrice();
}

// ---------- saving after a change ----------

void persistOrders(OrderManager& orders) {
    if (!FileHandler::saveOrders(orders)) cout << "Warning: could not save orders to disk.\n";
}

void persistWaitlist(WaitlistManager& waitlist) {
    if (!FileHandler::saveWaitlist(waitlist)) cout << "Warning: could not save the waitlist to disk.\n";
}

void persistPayments(PaymentManager& payments) {
    if (!FileHandler::saveTransactions(payments)) cout << "Warning: could not save payments to disk.\n";
}

// ---------- admin ----------

void adminMenu(MenuManager& menu, AuthManager& auth) {
    auto save = [&]() {
        if (!FileHandler::saveMenu(menu)) cout << "Warning: could not save the menu to disk.\n";
        };

    while (true) {
        cout << "\n--- ADMIN ---\n"
            << "1. Add menu item\n"
            << "2. Show menu\n"
            << "3. Filter by price range\n"
            << "4. Update a price\n"
            << "5. Remove an item\n"
            << "6. Add a staff account\n"
            << "0. Log out\n";
        int choice = readInt("Choose: ");

        if (choice == 0) return;

        if (choice == 1) {
            string name = readLine("Name: ");
            string category = readLine("Category: ");
            double price = readDouble("Price: ");
            if (name.empty() || price <= 0) {
                cout << "A name and a positive price are required.\n";
            }
            else {
                int id = menu.addItem(name, category, price);
                cout << "Added with id " << id << ".\n";
                save();
            }
        }
        else if (choice == 2) {
            printMenu(menu);
        }
        else if (choice == 3) {
            double low = readDouble("Lowest price: ");
            double high = readDouble("Highest price: ");
            vector<MenuItem> found = menu.itemsInPriceRange(low, high);
            if (found.empty()) cout << "No items in that range.\n";
            for (const MenuItem& m : found) cout << m << "\n";
        }
        else if (choice == 4) {
            printMenu(menu);
            int id = readInt("Item id: ");
            double price = readDouble("New price: ");
            if (price <= 0) {
                cout << "Price must be positive.\n";
            }
            else if (menu.updatePrice(id, price)) {
                cout << "Price updated.\n";
                save();
            }
            else {
                cout << "No such item.\n";
            }
        }
        else if (choice == 5) {
            printMenu(menu);
            int id = readInt("Item id to remove: ");
            if (menu.removeItem(id)) {
                cout << "Removed.\n";
                save();
            }
            else {
                cout << "No such item.\n";
            }
        }
        else if (choice == 6) {
            string username = readLine("New username: ");
            string password = readLine("Password: ");
            cout << "Role: 1 = Admin, 2 = Waiter, 3 = Chef, 4 = Cashier\n";
            int r = readInt("Role: ");
            if (r < 1 || r > 4) {
                cout << "Invalid role.\n";
            }
            else {
                Role role = (r == 1) ? Role::ADMIN : (r == 2) ? Role::WAITER
                    : (r == 3) ? Role::CHEF : Role::CASHIER;
                if (auth.addUser(username, password, role)) {
                    cout << "Account created.\n";
                    if (!FileHandler::saveUsers(auth)) cout << "Warning: could not save accounts to disk.\n";
                }
                else {
                    cout << "Could not create it (empty fields, a '|' character, or that username already exists).\n";
                }
            }
        }
        else {
            cout << "Invalid choice.\n";
        }
    }
}

// ---------- waitlist (reached from the waiter menu) ----------

void waitlistMenu(WaitlistManager& waitlist) {
    while (true) {
        cout << "\n--- WAITLIST ---\n"
            << "1. Add a customer\n"
            << "2. View the waitlist\n"
            << "3. Seat the next customer\n"
            << "4. Skip the next customer (send to the back)\n"
            << "5. Remove a customer by position\n"
            << "0. Back\n";
        int choice = readInt("Choose: ");

        if (choice == 0) return;

        if (choice == 1) {
            string name = readLine("Customer name: ");
            int size = readInt("Party size: ");
            if (waitlist.addCustomer(name, size)) {
                cout << "Added to the waitlist.\n";
                persistWaitlist(waitlist);
            }
            else {
                cout << "A name and a party size of at least 1 are required.\n";
            }
        }
        else if (choice == 2) {
            if (waitlist.size() == 0) cout << "The waitlist is empty.\n";
            else waitlist.print();
        }
        else if (choice == 3) {
            Customer seated;
            if (waitlist.seatNext(seated)) {
                cout << "Seat: " << seated << "\n";
                persistWaitlist(waitlist);
            }
            else {
                cout << "The waitlist is empty.\n";
            }
        }
        else if (choice == 4) {
            if (waitlist.skipNext()) {
                cout << "Moved to the back.\n";
                persistWaitlist(waitlist);
            }
            else {
                cout << "Need at least 2 customers to skip.\n";
            }
        }
        else if (choice == 5) {
            if (waitlist.size() == 0) { cout << "The waitlist is empty.\n"; continue; }
            waitlist.print();
            int position = readInt("Position to remove: ");
            Customer removed;
            if (waitlist.removeAt(position, removed)) {
                cout << "Removed " << removed << ".\n";
                persistWaitlist(waitlist);
            }
            else {
                cout << "No customer at that position.\n";
            }
        }
        else {
            cout << "Invalid choice.\n";
        }
    }
}

// ---------- waiter ----------

void waiterMenu(MenuManager& menu, OrderManager& orders, WaitlistManager& waitlist) {
    while (true) {
        cout << "\n--- WAITER ---\n"
            << "1. Start a new order\n"
            << "2. Add an item to the order\n"
            << "3. Remove an item from the order\n"
            << "4. Undo\n"
            << "5. Redo\n"
            << "6. View current order\n"
            << "7. Submit order to the kitchen\n"
            << "8. View active orders\n"
            << "9. Waitlist\n"
            << "0. Log out\n";
        int choice = readInt("Choose: ");

        if (choice == 0) return;

        if (choice == 1) {
            if (orders.hasDraftOrder()) cout << "(Replacing the unsubmitted order.)\n";
            int table = readInt("Table number: ");
            int id = orders.startOrder(table);
            cout << "Started order #" << id << " for table " << table << ".\n";
        }
        else if (choice == 2) {
            if (!orders.hasDraftOrder()) { cout << "Start an order first.\n"; continue; }
            printMenu(menu);
            int id = readInt("Item id: ");
            MenuItem* found = menu.getItem(id);
            if (found == nullptr) { cout << "No such item.\n"; continue; }
            MenuItem item = *found;                      // copy it right away
            int qty = readInt("Quantity: ");
            cout << (orders.addToDraft(item, qty) ? "Added.\n" : "Quantity must be at least 1.\n");
        }
        else if (choice == 3) {
            if (!orders.hasDraftOrder()) { cout << "Start an order first.\n"; continue; }
            printOrderDetails(orders.currentDraft());
            int id = readInt("Item id to remove: ");
            int qty = readInt("Quantity to remove: ");
            cout << (orders.removeFromDraft(id, qty) ? "Removed.\n" : "That item is not in the order.\n");
        }
        else if (choice == 4) {
            cout << (orders.undo() ? "Undone.\n" : "Nothing to undo.\n");
        }
        else if (choice == 5) {
            cout << (orders.redo() ? "Redone.\n" : "Nothing to redo.\n");
        }
        else if (choice == 6) {
            if (!orders.hasDraftOrder()) cout << "No order in progress.\n";
            else printOrderDetails(orders.currentDraft());
        }
        else if (choice == 7) {
            int id = orders.submitOrder();
            if (id == -1) {
                cout << "Nothing to submit (start an order and add items first).\n";
            }
            else {
                cout << "Order #" << id << " sent to the kitchen.\n";
                persistOrders(orders);
            }
        }
        else if (choice == 8) {
            if (orders.activeCount() == 0) cout << "No active orders.\n";
            else orders.printActive();
        }
        else if (choice == 9) {
            waitlistMenu(waitlist);
        }
        else {
            cout << "Invalid choice.\n";
        }
    }
}

// ---------- chef ----------

void chefMenu(OrderManager& orders) {
    while (true) {
        cout << "\n--- CHEF ---\n"
            << "1. Start the next order in the queue\n"
            << "2. Mark an order as ready\n"
            << "3. How many orders are waiting?\n"
            << "0. Log out\n";
        int choice = readInt("Choose: ");

        if (choice == 0) return;

        if (choice == 1) {
            int id = orders.startNextInKitchen();
            if (id == -1) {
                cout << "No orders waiting.\n";
            }
            else {
                cout << "Now preparing:\n";
                printOrderDetails(*orders.getOrder(id));
                persistOrders(orders);
            }
        }
        else if (choice == 2) {
            int id = readInt("Order id: ");
            if (orders.markReady(id)) {
                cout << "Marked as ready.\n";
                persistOrders(orders);
            }
            else {
                cout << "That order is not being prepared.\n";
            }
        }
        else if (choice == 3) {
            cout << orders.kitchenQueueSize() << " order(s) waiting.\n";
        }
        else {
            cout << "Invalid choice.\n";
        }
    }
}

// ---------- cashier ----------

void cashierMenu(OrderManager& orders, PaymentManager& payments) {
    while (true) {
        cout << "\n--- CASHIER ---\n"
            << "1. Take a payment\n"
            << "2. Transaction history (newest first)\n"
            << "3. Total revenue\n"
            << "0. Log out\n";
        int choice = readInt("Choose: ");

        if (choice == 0) return;

        if (choice == 1) {
            if (orders.activeCount() == 0) { cout << "No active orders.\n"; continue; }
            orders.printActive();
            int id = readInt("Order id to pay: ");
            Order* order = orders.getOrder(id);
            if (order == nullptr) { cout << "No such active order.\n"; continue; }
            if (order->getStatus() != OrderStatus::READY) {
                cout << "That order is not ready yet (status: " << statusToString(order->getStatus()) << ").\n";
                continue;
            }

            printOrderDetails(*order);
            Transaction bill = PaymentManager::billFor(*order);
            cout << "Subtotal: " << bill.subtotal << "\n"
                << "Tax (10%): " << bill.tax << "\n"
                << "Total due: " << bill.total << "\n";

            double paid = readDouble("Amount paid: ");
            Transaction receipt;
            if (payments.pay(*order, paid, receipt)) {
                cout << "Payment accepted. Change: " << receipt.change << "\n";
                Order finished;
                orders.removeOrder(id, finished);        // the order leaves the active list
                persistPayments(payments);               // record the money first,
                persistOrders(orders);                   // then update the order list
            }
            else {
                cout << "That is not enough to cover the total.\n";
            }
        }
        else if (choice == 2) {
            if (payments.count() == 0) cout << "No payments yet.\n";
            else payments.printHistory();
        }
        else if (choice == 3) {
            cout << "Total revenue: " << payments.totalRevenue()
                << " from " << payments.count() << " payment(s).\n";
        }
        else {
            cout << "Invalid choice.\n";
        }
    }
}

// ---------- main ----------

int main() {
    cout << fixed << setprecision(2);

    MenuManager menu;
    OrderManager orders;
    WaitlistManager waitlist;
    PaymentManager payments;
    AuthManager auth;

    // database: open it, make sure the tables exist, and list them
    try {
        FileHandler::ensureDataDir();
        Database db("data/restauranthub.db");
        initializeSchema(db);
        cout << "Database ready: SQLite " << sqlite3_libversion()
            << ", schema version " << db.userVersion() << ".\n";

        Statement tables(db.handle(),
            "SELECT name FROM sqlite_master WHERE type = 'table' ORDER BY name");
        cout << "Tables:";
        while (tables.step()) cout << " " << tables.columnText(0);
        cout << "\n";
    }
    catch (const exception& e) {
        cout << "Database error: " << e.what() << "\n";
    }



    // menu
    int skipped = 0;
    if (FileHandler::loadMenu(menu, skipped)) {
        cout << "Loaded " << menu.size() << " menu item(s) from disk.\n";
        if (skipped > 0) cout << "(" << skipped << " damaged line(s) were skipped.)\n";
    }
    else {
        // first run: start with a few items, and save them
        menu.addItem("Biryani", "Main", 500);
        menu.addItem("Karahi", "Main", 300);
        menu.addItem("Naan", "Bread", 50);
        menu.addItem("Lassi", "Drink", 150);
        FileHandler::saveMenu(menu);
        cout << "No saved menu found, so starter items were added.\n";
    }

    // staff accounts
    int skippedUsers = 0;
    if (!FileHandler::loadUsers(auth, skippedUsers) || auth.userCount() == 0) {
        auth.addStarterAccounts();                 // first run: create the four starter accounts
        FileHandler::saveUsers(auth);
        cout << "No saved accounts found, so starter accounts were created.\n";
    }
    else {
        cout << "Loaded " << auth.userCount() << " account(s) from disk.\n";
        if (skippedUsers > 0) cout << "(" << skippedUsers << " damaged line(s) were skipped.)\n";
    }

    // the service itself: orders, waitlist and payments (nothing to report on a first run)
    int skippedOrders = 0, skippedWaitlist = 0, skippedPayments = 0;
    bool hadOrders = FileHandler::loadOrders(orders, skippedOrders);
    bool hadWaitlist = FileHandler::loadWaitlist(waitlist, skippedWaitlist);
    bool hadPayments = FileHandler::loadTransactions(payments, skippedPayments);
    if (hadOrders || hadWaitlist || hadPayments) {
        cout << "Restored " << orders.activeCount() << " active order(s), "
            << waitlist.size() << " waiting customer(s) and "
            << payments.count() << " payment(s) from disk.\n";
        int damaged = skippedOrders + skippedWaitlist + skippedPayments;
        if (damaged > 0) cout << "(" << damaged << " damaged line(s) were skipped.)\n";
    }

    cout << "\n=== RESTAURANT HUB ===\n";
    int failedAttempts = 0;

    while (true) {
        cout << "\n--- LOGIN ---\n";
        string username = readLine("Username (leave blank to exit): ");
        if (username.empty()) break;
        string password = readLine("Password: ");

        User user;
        if (!auth.login(username, password, user)) {
            failedAttempts++;
            cout << "Wrong username or password.\n";
            if (failedAttempts >= 3) {
                cout << "Too many failed attempts. Exiting.\n";
                break;
            }
            continue;
        }

        failedAttempts = 0;
        cout << "\nWelcome, " << user.getUsername() << " (" << roleToString(user.getRole()) << ").\n";

        switch (user.getRole()) {
        case Role::ADMIN:   adminMenu(menu, auth); break;
        case Role::WAITER:  waiterMenu(menu, orders, waitlist); break;
        case Role::CHEF:    chefMenu(orders); break;
        case Role::CASHIER: cashierMenu(orders, payments); break;
        }
        cout << "\nLogged out.\n";
    }

    cout << "Goodbye!\n";
    return 0;
}
