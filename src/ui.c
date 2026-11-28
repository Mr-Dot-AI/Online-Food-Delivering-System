#include "ui.h"
#include "customer.h"
#include "menu.h"
#include "order.h"
#include "storage.h"
#include "utils.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void read_line(const char *prompt, char *buf, size_t size) {
    if (prompt) {
        printf("%s", prompt);
        fflush(stdout);
    }
    if (!fgets(buf, (int)size, stdin)) {
        buf[0] = '\0';
        return;
    }
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else {
        /* Flush excess characters on line */
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {}
    }
    trim_whitespace(buf);
}

static int read_int(const char *prompt, int min_val, int max_val) {
    char buf[64];
    while (true) {
        read_line(prompt, buf, sizeof(buf));
        if (buf[0] == '\0') {
            printf("  [!] Input cannot be empty.\n");
            continue;
        }
        char *endptr = NULL;
        long val = strtol(buf, &endptr, 10);
        if (endptr == buf || *endptr != '\0') {
            printf("  [!] Please enter a valid integer.\n");
            continue;
        }
        if (val < min_val || val > max_val) {
            printf("  [!] Value must be between %d and %d.\n", min_val, max_val);
            continue;
        }
        return (int)val;
    }
}

static double read_double(const char *prompt, double min_val, double max_val) {
    char buf[64];
    while (true) {
        read_line(prompt, buf, sizeof(buf));
        if (buf[0] == '\0') {
            printf("  [!] Input cannot be empty.\n");
            continue;
        }
        char *endptr = NULL;
        double val = strtod(buf, &endptr);
        if (endptr == buf || *endptr != '\0') {
            printf("  [!] Please enter a valid number.\n");
            continue;
        }
        if (val < min_val || val > max_val) {
            printf("  [!] Value must be between %.2f and %.2f.\n", min_val, max_val);
            continue;
        }
        return val;
    }
}

static void handle_search_menu(const MenuList *menu, bool only_available) {
    printf("\nSearch Menu By:\n");
    printf("  1. Food Name\n");
    printf("  2. Category\n");
    int choice = read_int("Choice: ", 1, 2);

    char query[MAX_NAME_LEN];
    read_line(choice == 1 ? "Enter food name keyword: " : "Enter category keyword: ",
              query, sizeof(query));

    size_t max_res = menu->count > 0 ? menu->count : 1;
    MenuItem *results = malloc(max_res * sizeof(MenuItem));
    if (!results) return;

    size_t found = (choice == 1)
                       ? menu_search_by_name(menu, query, results, max_res, only_available)
                       : menu_search_by_category(menu, query, results, max_res, only_available);

    menu_print_items(results, found,
                     choice == 1 ? "SEARCH RESULTS (BY NAME)" : "SEARCH RESULTS (BY CATEGORY)");
    free(results);
}

static void handle_sort_menu(MenuList *menu, bool only_available) {
    printf("\nSort Menu By:\n");
    printf("  1. Price (Low to High) [Merge Sort]\n");
    printf("  2. Price (High to Low) [Merge Sort]\n");
    printf("  3. Item ID (Ascending) [Merge Sort]\n");
    int choice = read_int("Choice: ", 1, 3);

    MenuSortMode mode = SORT_BY_ID_ASC;
    if (choice == 1) mode = SORT_BY_PRICE_ASC;
    else if (choice == 2) mode = SORT_BY_PRICE_DESC;

    menu_sort(menu, mode);
    menu_print(menu, only_available);
}

static void handle_place_order(MenuList *menu, CustomerTable *customers, OrderManager *om) {
    menu_print(menu, true);

    int avail_count = 0;
    for (size_t i = 0; i < menu->count; i++) {
        if (menu->items[i].available) avail_count++;
    }
    if (avail_count == 0) {
        printf("  [!] No food items are currently available.\n");
        return;
    }

    char phone[MAX_PHONE_LEN];
    char name[MAX_NAME_LEN];
    char address[MAX_ADDRESS_LEN];

    read_line("\nEnter Customer Phone Number: ", phone, sizeof(phone));
    if (phone[0] == '\0') {
        printf("  [!] Phone number is required.\n");
        return;
    }

    Customer *cust = customer_find_by_phone(customers, phone);
    if (cust) {
        printf("  [*] Welcome back, %s! (Customer ID: %d, Past Orders: %zu)\n",
               cust->name, cust->customer_id, cust->order_count);
    } else {
        read_line("Enter Customer Name: ", name, sizeof(name));
        if (name[0] == '\0') {
            printf("  [!] Customer name is required.\n");
            return;
        }
        read_line("Enter Delivery/Contact Address (optional): ", address, sizeof(address));
        cust = customer_register_or_get(customers, name, phone, address);
        if (!cust) {
            printf("  [!] Failed to register customer.\n");
            return;
        }
    }

    CartSelection cart[MAX_ITEMS_PER_ORDER];
    int cart_count = 0;

    printf("\nAdd items to your order (enter Item ID 0 when done):\n");
    while (cart_count < MAX_ITEMS_PER_ORDER) {
        int item_id = read_int("  Item ID (0 to finish): ", 0, 999999);
        if (item_id == 0) {
            break;
        }
        MenuItem *item = menu_find_by_id(menu, item_id);
        if (!item) {
            printf("  [!] Item ID %d not found.\n", item_id);
            continue;
        }
        if (!item->available) {
            printf("  [!] '%s' is currently unavailable.\n", item->name);
            continue;
        }
        int qty = read_int("  Quantity: ", 1, 100);
        cart[cart_count].item_id = item_id;
        cart[cart_count].quantity = qty;
        cart_count++;
        printf("  [+] Added %d x %s ($%.2f each)\n", qty, item->name, item->price);
    }

    if (cart_count == 0) {
        printf("  [!] No items selected. Order aborted.\n");
        return;
    }

    printf("\nOrder Type:\n");
    printf("  1. Dine-In  (No packaging/delivery fee)\n");
    printf("  2. Takeaway (+$1.00 packaging fee)\n");
    printf("  3. Delivery (+$1.00 packaging + $4.00 delivery, waived >= $40)\n");
    int type_choice = read_int("Select Order Type: ", 1, 3);
    OrderType otype = (OrderType)(type_choice - 1);

    printf("\nProcessing Priority:\n");
    printf("  1. Standard ($0.00)\n");
    printf("  2. Express Priority (+$3.00 surcharge, prioritized under Priority Policy)\n");
    int prio_choice = read_int("Select Priority: ", 1, 2);
    OrderPriority oprio = (prio_choice == 2) ? PRIORITY_EXPRESS : PRIORITY_STANDARD;

    char promo[MAX_PROMO_LEN];
    read_line("Promo Code (press Enter to skip, or try SAVE10): ", promo, sizeof(promo));

    int order_id = order_place(om, menu, cust, cart, cart_count, otype, oprio, promo);
    if (order_id < 0) {
        printf("  [!] Could not place order.\n");
        return;
    }

    Order *placed = order_find_by_id(om, order_id);
    if (placed) {
        storage_format_receipt(placed, stdout);
        char receipt_path[256];
        if (storage_save_receipt(placed, receipt_path, sizeof(receipt_path))) {
            printf("  [*] Receipt saved to: %s\n", receipt_path);
        }
    }
    storage_save_all(menu, customers, om);
}

static void handle_view_receipt(const OrderManager *om) {
    int oid = read_int("Enter Order ID: ", 1, 9999999);
    const Order *ord = order_find_by_id(om, oid);
    if (!ord) {
        printf("  [!] Order #%d not found.\n", oid);
        return;
    }
    storage_format_receipt(ord, stdout);
    char receipt_path[256];
    if (storage_save_receipt(ord, receipt_path, sizeof(receipt_path))) {
        printf("  [*] Receipt exported to: %s\n", receipt_path);
    }
}

static void handle_cancel_order(MenuList *menu, CustomerTable *customers, OrderManager *om) {
    int oid = read_int("Enter Order ID to cancel: ", 1, 9999999);
    Order *ord = order_find_by_id(om, oid);
    if (!ord) {
        printf("  [!] Order #%d not found.\n", oid);
        return;
    }
    if (ord->status != STATUS_PENDING) {
        printf("  [!] Order #%d has status '%s' and is not eligible for cancellation (only PENDING orders can be cancelled).\n",
               oid, order_status_to_str(ord->status));
        return;
    }
    if (order_cancel(om, customers, oid)) {
        printf("  [*] Order #%d has been cancelled and removed from queue.\n", oid);
        storage_save_all(menu, customers, om);
    }
}

static void handle_customer_history(const CustomerTable *customers, const OrderManager *om) {
    printf("\nLookup Customer By:\n");
    printf("  1. Phone Number (O(1) Hash Table Lookup)\n");
    printf("  2. Customer ID\n");
    printf("  3. Customer Name\n");
    int choice = read_int("Choice: ", 1, 3);

    Customer *cust = NULL;
    if (choice == 1) {
        char phone[MAX_PHONE_LEN];
        read_line("Enter Phone Number: ", phone, sizeof(phone));
        cust = customer_find_by_phone(customers, phone);
    } else if (choice == 2) {
        int cid = read_int("Enter Customer ID: ", 1, 9999999);
        cust = customer_find_by_id(customers, cid);
    } else {
        char name[MAX_NAME_LEN];
        read_line("Enter Name Keyword: ", name, sizeof(name));
        Customer *matches[32];
        size_t n = customer_search_by_name(customers, name, matches, 32);
        if (n == 0) {
            printf("  [!] No matching customers found.\n");
            return;
        }
        if (n == 1) {
            cust = matches[0];
        } else {
            printf("\nMatching Customers:\n");
            for (size_t i = 0; i < n; i++) {
                printf("  %zu. [ID %d] %s (%s)\n",
                       i + 1, matches[i]->customer_id, matches[i]->name, matches[i]->phone);
            }
            int pick = read_int("Select customer #: ", 1, (int)n);
            cust = matches[pick - 1];
        }
    }

    if (!cust) {
        printf("  [!] Customer not found.\n");
        return;
    }
    order_print_customer_history(om, cust);
}

static void customer_portal(MenuList *menu, CustomerTable *customers, OrderManager *om) {
    while (true) {
        printf("\n--- CUSTOMER PORTAL ---\n");
        printf("  1. View Available Food Menu\n");
        printf("  2. Search Food Items (Name / Category)\n");
        printf("  3. Sort Menu by Price / ID\n");
        printf("  4. Place a New Order\n");
        printf("  5. View / Export Order Receipt\n");
        printf("  6. View My Order History\n");
        printf("  7. Cancel Eligible Pending Order\n");
        printf("  0. Back to Main Menu\n");
        int ch = read_int("Select option: ", 0, 7);

        switch (ch) {
            case 1: menu_print(menu, true); break;
            case 2: handle_search_menu(menu, true); break;
            case 3: handle_sort_menu(menu, true); break;
            case 4: handle_place_order(menu, customers, om); break;
            case 5: handle_view_receipt(om); break;
            case 6: handle_customer_history(customers, om); break;
            case 7: handle_cancel_order(menu, customers, om); break;
            case 0: return;
        }
    }
}

static void order_processing_portal(MenuList *menu, CustomerTable *customers, OrderManager *om) {
    while (true) {
        printf("\n--- KITCHEN & ORDER PROCESSING ---\n");
        printf("  Active Policy: %s\n", policy_to_str(order_get_policy(om)));
        printf("  1. View Pending Orders (in Policy Order)\n");
        printf("  2. Process Next Order\n");
        printf("  3. Update Order Status (Preparing -> Ready -> Completed)\n");
        printf("  4. Cancel Eligible Order (Pending Only)\n");
        printf("  5. Switch Order-Processing Policy (FIFO <-> Priority)\n");
        printf("  6. View In-Progress Orders (Preparing / Ready)\n");
        printf("  7. View All Orders\n");
        printf("  0. Back to Main Menu\n");
        int ch = read_int("Select option: ", 0, 7);

        switch (ch) {
            case 1:
                order_print_pending(om);
                break;
            case 2: {
                Order *next = order_process_next(om);
                if (!next) {
                    printf("  [!] No pending orders to process.\n");
                } else {
                    printf("  [*] Now PREPARING Order #%d (%s, Priority: %s):\n",
                           next->order_id, next->customer_name,
                           priority_to_str(next->priority));
                    order_print_summary(next);
                    storage_save_orders(om, ORDER_DATA_FILE);
                }
                break;
            }
            case 3: {
                order_print_all(om);
                int oid = read_int("Enter Order ID to update: ", 1, 9999999);
                Order *ord = order_find_by_id(om, oid);
                if (!ord) {
                    printf("  [!] Order #%d not found.\n", oid);
                    break;
                }
                printf("  Current Status: %s\n", order_status_to_str(ord->status));
                if (ord->status == STATUS_CANCELLED || ord->status == STATUS_COMPLETED) {
                    printf("  [!] Finalized orders cannot be updated.\n");
                    break;
                }
                printf("  Select New Status:\n");
                printf("    1. PREPARING\n");
                printf("    2. READY\n");
                printf("    3. COMPLETED\n");
                int s = read_int("  Choice: ", 1, 3);
                OrderStatus target = (OrderStatus)s; /* 1=PREPARING, 2=READY, 3=COMPLETED */
                if (order_update_status(om, oid, target)) {
                    printf("  [*] Order #%d updated to %s.\n",
                           oid, order_status_to_str(target));
                    storage_save_orders(om, ORDER_DATA_FILE);
                } else {
                    printf("  [!] Status update failed.\n");
                }
                break;
            }
            case 4:
                order_print_pending(om);
                handle_cancel_order(menu, customers, om);
                break;
            case 5: {
                printf("  Select Order-Processing Policy:\n");
                printf("    1. FIFO (First-In, First-Out Linked Queue)\n");
                printf("    2. PRIORITY (Express-First Binary Max-Heap)\n");
                int p = read_int("  Choice: ", 1, 2);
                order_set_policy(om, p == 1 ? POLICY_FIFO : POLICY_PRIORITY);
                printf("  [*] Policy changed to: %s\n",
                       policy_to_str(order_get_policy(om)));
                storage_save_orders(om, ORDER_DATA_FILE);
                break;
            }
            case 6:
                order_print_active(om);
                break;
            case 7:
                order_print_all(om);
                break;
            case 0:
                return;
        }
    }
}

static void menu_admin_portal(MenuList *menu) {
    while (true) {
        printf("\n--- MENU MANAGEMENT (ADMIN) ---\n");
        printf("  1. Display Complete Menu (Including Unavailable)\n");
        printf("  2. Add New Food Item\n");
        printf("  3. Update Item Price\n");
        printf("  4. Update Item Availability Status\n");
        printf("  5. Remove Specific Unavailable Item\n");
        printf("  6. Remove ALL Unavailable Items\n");
        printf("  7. Sort Complete Menu (Price / ID)\n");
        printf("  8. Search Complete Menu (Name / Category)\n");
        printf("  0. Back to Main Menu\n");
        int ch = read_int("Select option: ", 0, 8);

        switch (ch) {
            case 1:
                menu_print(menu, false);
                break;
            case 2: {
                char name[MAX_NAME_LEN];
                char cat[MAX_CATEGORY_LEN];
                read_line("Food Name: ", name, sizeof(name));
                read_line("Category (e.g., Starters, Pizza, Mains, Beverages, Desserts): ",
                          cat, sizeof(cat));
                double price = read_double("Price ($): ", 0.01, 10000.0);
                int avail = read_int("Available? (1 = Yes, 0 = No): ", 0, 1);
                int new_id = menu_add_item(menu, name, cat, price, avail == 1);
                if (new_id > 0) {
                    printf("  [*] Added '%s' with Item ID %d.\n", name, new_id);
                    storage_save_menu(menu, MENU_DATA_FILE);
                } else {
                    printf("  [!] Failed to add menu item.\n");
                }
                break;
            }
            case 3: {
                menu_print(menu, false);
                int id = read_int("Enter Item ID to update price: ", 1, 999999);
                double price = read_double("New Price ($): ", 0.01, 10000.0);
                if (menu_update_price(menu, id, price)) {
                    printf("  [*] Price updated for Item ID %d.\n", id);
                    storage_save_menu(menu, MENU_DATA_FILE);
                } else {
                    printf("  [!] Item ID %d not found.\n", id);
                }
                break;
            }
            case 4: {
                menu_print(menu, false);
                int id = read_int("Enter Item ID: ", 1, 999999);
                int avail = read_int("Set Availability (1 = Available, 0 = Unavailable): ", 0, 1);
                if (menu_set_availability(menu, id, avail == 1)) {
                    printf("  [*] Availability updated for Item ID %d.\n", id);
                    storage_save_menu(menu, MENU_DATA_FILE);
                } else {
                    printf("  [!] Item ID %d not found.\n", id);
                }
                break;
            }
            case 5: {
                menu_print(menu, false);
                int id = read_int("Enter Unavailable Item ID to remove: ", 1, 999999);
                if (menu_remove_item_if_unavailable(menu, id)) {
                    printf("  [*] Unavailable item #%d removed from menu.\n", id);
                    storage_save_menu(menu, MENU_DATA_FILE);
                } else {
                    printf("  [!] Could not remove item #%d (not found or still marked Available).\n", id);
                }
                break;
            }
            case 6: {
                int removed = menu_remove_all_unavailable(menu);
                printf("  [*] Removed %d unavailable item(s) from menu.\n", removed);
                if (removed > 0) {
                    storage_save_menu(menu, MENU_DATA_FILE);
                }
                break;
            }
            case 7:
                handle_sort_menu(menu, false);
                break;
            case 8:
                handle_search_menu(menu, false);
                break;
            case 0:
                return;
        }
    }
}

static void reports_and_customers_portal(MenuList *menu, CustomerTable *customers,
                                         OrderManager *om) {
    while (true) {
        printf("\n--- CUSTOMERS & SALES REPORTS ---\n");
        printf("  1. View All Registered Customers\n");
        printf("  2. View Customer Order History\n");
        printf("  3. Daily Sales Report (Today)\n");
        printf("  4. Daily Sales Report (Specific Date / ALL)\n");
        printf("  5. Save All Data Now\n");
        printf("  0. Back to Main Menu\n");
        int ch = read_int("Select option: ", 0, 5);

        switch (ch) {
            case 1:
                customer_print_all(customers);
                break;
            case 2:
                handle_customer_history(customers, om);
                break;
            case 3: {
                DailySalesReport report;
                order_compute_daily_report(om, NULL, &report);
                order_print_daily_report(&report);
                char path[256];
                if (storage_save_daily_report(&report, path, sizeof(path))) {
                    printf("  [*] Report saved to: %s\n", path);
                }
                break;
            }
            case 4: {
                char date_buf[MAX_DATE_LEN];
                read_line("Enter Date (YYYY-MM-DD) or ALL: ", date_buf, sizeof(date_buf));
                DailySalesReport report;
                order_compute_daily_report(om, date_buf, &report);
                order_print_daily_report(&report);
                char path[256];
                if (storage_save_daily_report(&report, path, sizeof(path))) {
                    printf("  [*] Report saved to: %s\n", path);
                }
                break;
            }
            case 5:
                if (storage_save_all(menu, customers, om)) {
                    printf("  [*] All menu, customer, and order records saved.\n");
                } else {
                    printf("  [!] Error saving data files.\n");
                }
                break;
            case 0:
                return;
        }
    }
}

void ui_run(MenuList *menu, CustomerTable *customers, OrderManager *om) {
    printf("================================================================================\n");
    printf("          BISTRO EXPRESS - ONLINE FOOD ORDERING & MANAGEMENT SYSTEM\n");
    printf("================================================================================\n");
    printf("  Loaded: %zu menu item(s) | %zu customer(s) | %zu order(s)\n",
           menu->count, customers->count, om->count);

    while (true) {
        printf("\n=== MAIN MENU ===\n");
        printf("  1. Customer Portal (Browse, Search, Sort, Order, Receipts, History)\n");
        printf("  2. Kitchen & Order Processing (Queue/Priority Policy, Status, Cancel)\n");
        printf("  3. Menu Administration (Add, Update Price/Availability, Remove, Sort)\n");
        printf("  4. Customer Records & Daily Sales Reports\n");
        printf("  0. Save & Exit\n");

        int choice = read_int("Select section: ", 0, 4);
        switch (choice) {
            case 1: customer_portal(menu, customers, om); break;
            case 2: order_processing_portal(menu, customers, om); break;
            case 3: menu_admin_portal(menu); break;
            case 4: reports_and_customers_portal(menu, customers, om); break;
            case 0:
                storage_save_all(menu, customers, om);
                printf("\nAll records saved. Goodbye!\n");
                return;
        }
    }
}
