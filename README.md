# Bistro Express - Online Food Ordering System (C)

A modular, file-backed Online Food Ordering and Restaurant Order Processing System implemented in C (`-std=c11`).

## Features

- **Menu Management & Discovery**
  - View available food items or the complete menu (Item ID, name, category, price, availability status).
  - Search food items by name (case-insensitive substring match) or category.
  - Sort menu items by price (ascending/descending) or Item ID using **Merge Sort** ($O(n \log n)$).
  - Fast exact lookup by Item ID using **Binary Search** ($O(\log n)$).
  - Admin operations: add new items, update prices, toggle availability, remove specific unavailable items, or purge all unavailable items.

- **Customer Records & Order History**
  - Registered customer storage using a **Hash Table** (separate chaining by phone number) for $O(1)$ average lookup, plus lookup by Customer ID or name.
  - Tracks full per-customer order history and total spending.

- **Ordering, Billing, Discounts & Charges**
  - Multi-item selection with quantity validation and automatic duplicate-item merging.
  - Itemized billing calculation:
    - **Discounts**: Bulk order discounts (10% at $\ge \$50$, 15% at $\ge \$100$), promo code (`SAVE10` for 10% off), and returning-customer loyalty discount (+5% after $\ge 2$ prior valid orders).
    - **Taxes & Charges**: 5% GST tax (on discounted subtotal), takeaway/delivery packaging fee (`$1.00`), delivery fee (`$4.00`, waived at $\ge \$40$), and optional Express Priority surcharge (`$3.00`).

- **Order Processing Policies & Lifecycle**
  - Switchable order-processing policies:
    - **FIFO Queue** (linked queue): First-In, First-Out order arrival processing.
    - **Priority Queue** (binary max-heap): Processes `EXPRESS` orders before `STANDARD` orders while preserving FIFO arrival order within the same priority tier.
  - View pending orders in exact active-policy order, process the next order, update statuses (`PENDING -> PREPARING -> READY -> COMPLETED`), and cancel eligible `PENDING` orders.

- **Receipts, Daily Sales Reports & Persistence**
  - Generates formatted order receipts on screen and exports them to `data/receipts/receipt_<order_id>.txt`.
  - Computes daily sales reports (total orders by status, gross subtotal, discounts, taxes, extra charges, and net revenue) and exports them to `data/reports/sales_report_<date>.txt`.
  - Binary persistence (`data/menu.dat`, `data/customers.dat`, `data/orders.dat`) with magic headers and version checks.

## Project Structure

- `include/` — Header files (`types.h`, `utils.h`, `menu.h`, `customer.h`, `order.h`, `storage.h`, `ui.h`)
- `src/` — Implementation modules (`main.c`, `utils.c`, `menu.c`, `customer.c`, `order.c`, `storage.c`, `ui.c`)
- `tests/` — Automated unit & integration tests (`test_system.c`)
- `Makefile` — Build and test targets

## Build & Run

Compile the application and test suite with GCC:

```bash
gcc -std=c11 -Wall -Wextra -pedantic -Iinclude src/utils.c src/menu.c src/customer.c src/order.c src/storage.c src/ui.c src/main.c -o food_ordering.exe
gcc -std=c11 -Wall -Wextra -pedantic -Iinclude src/utils.c src/menu.c src/customer.c src/order.c src/storage.c tests/test_system.c -o test_system.exe
```

Run the automated test suite:

```bash
./test_system.exe
```

Run the interactive application:

```bash
./food_ordering.exe
```
