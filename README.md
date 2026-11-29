# RestaurantHub

A role-based restaurant management system written in C++ where every core feature is powered by a **hand-written data structure** (no `std::stack`, `std::queue`, `std::list` or `std::unordered_map` in the logic). Built to practise data structures and algorithms on a project that behaves like a real application: staff log in, take orders, cook them, and get paid.

> **Status:** working console application. Data is held in memory (persistence, tests and a GUI are on the [roadmap](#roadmap)).

---

## Features

| Role | What they can do |
|---|---|
| **Admin** | Add, update and remove menu items; list the menu sorted by price; filter by price range; create staff accounts |
| **Waiter** | Build an order with **undo / redo**; submit it to the kitchen; view active orders; manage the customer **waitlist** (add, seat, skip, remove) |
| **Chef** | Take the next order from the kitchen queue (first in, first out); mark orders ready |
| **Cashier** | Bill ready orders (10% tax), take payment and give change; view transaction history (newest first); see total revenue |

An order moves through a fixed lifecycle, and each step is only allowed for the right role:

```
draft (waiter) -> pending (submitted) -> preparing (chef) -> ready (chef) -> paid and removed (cashier)
```

---

## Data structures and where they are used

Every structure is a template class in `DataStructures/`, written from scratch.

| Structure | Used for | Key operations | Time complexity |
|---|---|---|---|
| **Stack** | Undo / redo while building an order; transaction history | `push`, `pop`, `peek` | O(1) |
| **Queue** | Kitchen queue (first come, first served) | `enqueue`, `dequeue`, `peek` | O(1) |
| **Doubly linked list** | Active (unpaid) orders, with removal from the middle for cancellations | `pushBack`, `popFront`, `removeAt`, `at` | O(1) at the ends; O(n) by index (walks from the nearer end) |
| **Circular linked list** | Customer waitlist with a "skip to the back" rotation | `addBack`, `removeFront`, `rotate` | O(1); `removeAt` is O(n) |
| **Binary search tree** | Menu kept sorted by price; price-range queries | `insert`, `find`, `remove`, `inOrder`, `rangeQuery` | O(log n) average, O(n) worst case (unbalanced); `rangeQuery` is O(h + k) |
| **Hash map** (BST buckets) | Menu lookup by id; staff accounts by username | `insert`, `find`, `remove` | O(1) average; resizes at 75% load |

### Design notes

- **Hash map with BST buckets.** Each bucket is a BST instead of a linked chain, so even a badly distributed hash degrades to O(log n) per bucket, not O(n). The table doubles in size when it passes 75% load and re-hashes every key.
- **Two structures kept in sync.** `MenuManager` stores items in a hash map (fast lookup by id) *and* a BST keyed by `(price, id)` (sorted view and range queries). The `(price, id)` pair means two dishes with the same price do not overwrite each other. Changing a price removes the old tree entry and inserts a new one.
- **Undo / redo with two stacks.** Each action is pushed onto the undo stack. Undoing pops it, reverses it, and pushes it onto the redo stack. A new action clears the redo stack, because redoing an abandoned timeline would be wrong.
- **The kitchen queue holds order ids, not orders.** The real orders live in the doubly linked list, so the queue cannot hold stale copies. A cancelled order's id is simply skipped when it reaches the front.
- **Printing a stack without losing it.** A stack cannot be iterated, so `PaymentManager::printHistory` pops everything into a second stack and then back.
- **Safe memory handling.** Every node-based structure frees its nodes in its destructor, and copying is disabled (`= delete`) on classes that own raw pointers, to prevent double deletes.

---

## Project structure

```
MyRestaurantHub/
|-- DataStructures/        Stack.h, Queue.h, DoublyLinkedList.h,
|                          CircularLinkedList.h, BST.h, HashMap.h
|-- Models/                MenuItem.h, Order.h, Customer.h,
|                          Transaction.h, User.h
|-- Managers/              MenuManager.h, OrderManager.h, WaitlistManager.h,
|                          PaymentManager.h, AuthManager.h
|-- Main.cpp               Login and the four role menus
`-- README.md
```

Layers depend only downwards, which keeps each part easy to test and replace:

```
Main.cpp (console menus)  ->  Managers (business logic)  ->  Models + DataStructures
```

- **DataStructures** know nothing about restaurants.
- **Models** are plain data classes (items, orders, customers, transactions, users).
- **Managers** combine the two and expose the operations the menus need.
- **Main.cpp** is the only file that reads from or prints to the console, so a different front end can reuse the managers unchanged.

---

## Build and run

**Requirements:** Windows, Visual Studio 2022 with the **Desktop development with C++** workload, C++17 or later.

1. Clone the repository.
2. Open `MyRestaurantHub.sln` in Visual Studio.
3. Select **Debug** and **x64**.
4. Press **Ctrl+F5** to build and run.

All code is header-only apart from `Main.cpp`, so there are no extra libraries to install.

### Default accounts

| Username | Password | Role |
|---|---|---|
| `admin` | `admin123` | Admin |
| `waiter` | `waiter123` | Waiter |
| `chef` | `chef123` | Chef |
| `cashier` | `cashier123` | Cashier |

The admin can create more accounts from the admin menu. Three wrong logins in a row exit the program.

### Try this walkthrough

1. Log in as **waiter**, start an order for a table, add a few items, try **undo** and **redo**, then **submit** it.
2. Log out and log in as **chef**. Start the next order, then mark it ready.
3. Log in as **cashier**. Pay the order (try an amount that is too small first), then check the history and revenue.

---

## Known limitations

- **No persistence yet.** Menu items, orders and accounts are lost when the program exits.
- **Plain-text passwords.** Fine for a learning project, not for a real system, which would store salted hashes.
- **The BST is not self-balancing.** Inserting keys in sorted order degrades it to a linked list. An AVL or red-black tree would guarantee O(log n).
- **Pointers returned by `find` and `getItem` are short-lived.** A later insert can resize the hash map and move the data, so use the pointer right away.
- **Single-threaded and console only.**

---

## Roadmap

- [ ] Save and load data to disk
- [ ] Unit tests for every data structure
- [ ] SQLite storage in place of flat files
- [ ] Benchmarks against `std::unordered_map` and `std::map`
- [ ] Sales reports and analytics
- [ ] Graphical interface (wxWidgets) on top of the same managers
- [ ] Self-balancing tree

---

## What this project demonstrates

- Implementing core data structures from scratch with templates, including manual memory management
- Choosing a structure to fit each requirement and explaining the trade-offs
- Layered design: data structures, models, business logic and user interface kept separate
- Defensive input handling and clear error behaviour (exceptions for misuse, return values for expected failures)
