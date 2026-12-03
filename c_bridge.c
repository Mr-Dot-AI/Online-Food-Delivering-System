/*
 * c_bridge.c — Non-invasive CLI/JSON bridge over Night_Spice.c
 * Compiles Night_Spice.c directly without modifying Night_Spice.c or Q5.c.
 *
 * Compile: gcc -O2 -Wall c_bridge.c -o night_spice_bridge.exe
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define main night_spice_cli_main
#include "Night_Spice.c"
#undef main

static void read_stdin_str(char *buf, int size) {
    if (fgets(buf, size, stdin) == NULL) {
        buf[0] = '\0';
        return;
    }
    buf[strcspn(buf, "\r\n")] = '\0';
}

static int read_stdin_int(int *out) {
    char line[128], *end;
    long val;
    read_stdin_str(line, sizeof(line));
    if (line[0] == '\0') return 0;
    val = strtol(line, &end, 10);
    while (*end == ' ' || *end == '\t') end++;
    if (end == line || *end != '\0') return 0;
    *out = (int)val;
    return 1;
}

static int read_stdin_float(float *out) {
    char line[128], *end;
    float val;
    read_stdin_str(line, sizeof(line));
    if (line[0] == '\0') return 0;
    val = strtof(line, &end);
    while (*end == ' ' || *end == '\t') end++;
    if (end == line || *end != '\0') return 0;
    *out = val;
    return 1;
}

static void print_json_str(const char *s) {
    const unsigned char *p = (const unsigned char *)s;
    putchar('"');
    while (*p) {
        unsigned char c = *p++;
        switch (c) {
            case '"':  fputs("\\\"", stdout); break;
            case '\\': fputs("\\\\", stdout); break;
            case '\b': fputs("\\b", stdout); break;
            case '\f': fputs("\\f", stdout); break;
            case '\n': fputs("\\n", stdout); break;
            case '\r': fputs("\\r", stdout); break;
            case '\t': fputs("\\t", stdout); break;
            default:
                if (c < 0x20) {
                    printf("\\u%04x", c);
                } else {
                    putchar(c);
                }
        }
    }
    putchar('"');
}

static int fail_json(int http_status, const char *msg) {
    printf("{\"status\":%d,\"error\":", http_status);
    print_json_str(msg);
    printf("}\n");
    return 1;
}

static void print_food_json(const Food *f) {
    printf("{\"id\":%d,\"name\":", f->id);
    print_json_str(f->name);
    printf(",\"category\":");
    print_json_str(f->category);
    printf(",\"price\":%.2f,\"available\":%d}", f->price, f->available);
}

static void print_customer_json(const Customer *c) {
    printf("{\"id\":%d,\"name\":", c->id);
    print_json_str(c->name);
    printf(",\"phone\":");
    print_json_str(c->phone);
    printf(",\"address\":");
    print_json_str(c->address);
    printf(",\"email\":");
    print_json_str(c->email);
    putchar('}');
}

static void print_order_json(const Order *o) {
    int c, i, cust_idx = -1;
    for (c = 0; c < customerCount; c++) {
        if (customers[c].id == o->customerId) {
            cust_idx = c;
            break;
        }
    }

    printf("{\"id\":%d,\"customerId\":%d,\"customerPhone\":", o->id, o->customerId);
    print_json_str(o->customerPhone);
    printf(",\"customerName\":");
    print_json_str(cust_idx >= 0 ? customers[cust_idx].name : "");
    printf(",\"customerAddress\":");
    print_json_str(cust_idx >= 0 ? customers[cust_idx].address : "");
    printf(",\"customerEmail\":");
    print_json_str(cust_idx >= 0 ? customers[cust_idx].email : "");
    printf(",\"items\":[");

    for (i = 0; i < o->itemCount; i++) {
        float line_total = o->items[i].price * o->items[i].quantity;
        if (i > 0) putchar(',');
        printf("{\"foodId\":%d,\"foodName\":", o->items[i].foodId);
        print_json_str(o->items[i].foodName);
        printf(",\"quantity\":%d,\"price\":%.2f,\"lineTotal\":%.2f}",
               o->items[i].quantity, o->items[i].price, line_total);
    }

    printf("],\"itemCount\":%d,\"subtotal\":%.2f,\"discount\":%.2f,\"extraCharge\":%.2f,\"total\":%.2f,\"date\":",
           o->itemCount, o->subtotal, o->discount, o->extraCharge, o->total);
    print_json_str(o->date);
    printf(",\"status\":");
    print_json_str(o->status);
    putchar('}');
}

static int cmd_menu(int include_unavailable) {
    int i, first = 1;
    printf("{\"items\":[");
    for (i = 0; i < foodCount; i++) {
        if (!include_unavailable && !foods[i].available) continue;
        if (!first) putchar(',');
        print_food_json(&foods[i]);
        first = 0;
    }
    printf("]}\n");
    return 0;
}

static int cmd_place_order(void) {
    char name[NAME_LEN], phone[PHONE_LEN], address[ADDRESS_LEN], email[EMAIL_LEN];
    int n_items = 0, i, k, customerIndex;
    Order o;

    if (orderCount >= MAX_ORDERS) {
        return fail_json(400, "Order storage is full.");
    }

    read_stdin_str(name, sizeof(name));
    read_stdin_str(phone, sizeof(phone));
    read_stdin_str(address, sizeof(address));
    read_stdin_str(email, sizeof(email));

    if (name[0] == '\0' || phone[0] == '\0' || address[0] == '\0') {
        return fail_json(400, "Full name, phone number, and complete address are required.");
    }
    if (!read_stdin_int(&n_items) || n_items <= 0) {
        return fail_json(400, "Your cart is empty.");
    }

    memset(&o, 0, sizeof(o));
    for (k = 0; k < n_items; k++) {
        char pair_line[128];
        int fid = 0, qty = 0, idx;
        read_stdin_str(pair_line, sizeof(pair_line));
        if (sscanf(pair_line, "%d %d", &fid, &qty) != 2) {
            return fail_json(400, "Invalid cart item.");
        }
        if (qty <= 0) {
            return fail_json(400, "Quantity must be greater than zero.");
        }
        idx = findFoodById(fid);
        if (idx < 0) {
            return fail_json(400, "Selected food item was not found on the menu.");
        }
        if (!foods[idx].available) {
            return fail_json(400, "One of the selected food items is currently unavailable.");
        }

        for (i = 0; i < o.itemCount && o.items[i].foodId != fid; i++) {}
        if (i < o.itemCount) {
            o.items[i].quantity += qty;
        } else {
            if (o.itemCount >= MAX_ORDER_ITEMS) {
                return fail_json(400, "Maximum 20 distinct items per order allowed.");
            }
            o.items[o.itemCount].foodId = fid;
            strcpy(o.items[o.itemCount].foodName, foods[idx].name);
            o.items[o.itemCount].price = foods[idx].price;
            o.items[o.itemCount].quantity = qty;
            o.itemCount++;
        }
    }

    if (o.itemCount == 0) {
        return fail_json(400, "No items selected. Order not placed.");
    }

    /* Customer upsert matching Night_Spice.c collectCustomer() */
    customerIndex = findCustomerByPhone(phone);
    if (customerIndex >= 0) {
        strcpy(customers[customerIndex].name, name);
        strcpy(customers[customerIndex].address, address);
        if (email[0] != '\0') {
            strcpy(customers[customerIndex].email, email);
        }
    } else {
        if (customerCount >= MAX_CUSTOMERS) {
            return fail_json(400, "Customer database is full.");
        }
        customerIndex = customerCount++;
        customers[customerIndex].id = customerCount;
        strcpy(customers[customerIndex].phone, phone);
        strcpy(customers[customerIndex].name, name);
        strcpy(customers[customerIndex].address, address);
        strcpy(customers[customerIndex].email, email);
    }

    o.id = nextOrderId();
    o.customerId = customers[customerIndex].id;
    strcpy(o.customerPhone, customers[customerIndex].phone);
    strcpy(o.status, "Pending");
    {
        time_t now = time(NULL);
        struct tm *t = localtime(&now);
        strftime(o.date, sizeof(o.date), "%Y-%m-%d", t);
    }

    for (i = 0; i < o.itemCount; i++) {
        o.subtotal += o.items[i].price * o.items[i].quantity;
    }
    o.discount = (o.subtotal >= 500.0f) ? o.subtotal * 0.05f : 0.0f;
    o.extraCharge = 0.0f;
    o.total = o.subtotal - o.discount + o.extraCharge;

    orders[orderCount++] = o;
    saveData();

    printf("{\"order\":");
    print_order_json(&o);
    printf("}\n");
    return 0;
}

static int cmd_track_order(void) {
    int id = 0, i;
    char phone[PHONE_LEN];

    if (!read_stdin_int(&id)) {
        return fail_json(400, "Please enter a valid numeric Order ID.");
    }
    read_stdin_str(phone, sizeof(phone));
    if (phone[0] == '\0') {
        return fail_json(400, "Phone number is required.");
    }

    for (i = 0; i < orderCount; i++) {
        if (orders[i].id == id) {
            if (strcmp(phone, orders[i].customerPhone) != 0) {
                return fail_json(403, "Phone number does not match this order.");
            }
            printf("{\"order\":");
            print_order_json(&orders[i]);
            printf("}\n");
            return 0;
        }
    }
    return fail_json(404, "Order ID not found.");
}

static int cmd_history(void) {
    char phone[PHONE_LEN];
    int i, first = 1;

    read_stdin_str(phone, sizeof(phone));
    if (phone[0] == '\0') {
        return fail_json(400, "Phone number is required.");
    }

    printf("{\"orders\":[");
    for (i = orderCount - 1; i >= 0; i--) {
        if (strcmp(orders[i].customerPhone, phone) == 0) {
            if (!first) putchar(',');
            print_order_json(&orders[i]);
            first = 0;
        }
    }
    printf("]}\n");
    return 0;
}

static int cmd_cancel_order(void) {
    int id = 0, i;
    char phone[PHONE_LEN];

    if (!read_stdin_int(&id)) {
        return fail_json(400, "Invalid Order ID.");
    }
    read_stdin_str(phone, sizeof(phone));
    if (phone[0] == '\0') {
        return fail_json(400, "Phone number is required.");
    }

    for (i = 0; i < orderCount; i++) {
        if (orders[i].id == id) {
            if (strcmp(phone, orders[i].customerPhone) != 0) {
                return fail_json(403, "Phone number does not match this order.");
            }
            if (strcmp(orders[i].status, "Pending") != 0) {
                return fail_json(400, "Only pending orders can be cancelled.");
            }
            strcpy(orders[i].status, "Cancelled");
            saveData();
            printf("{\"order\":");
            print_order_json(&orders[i]);
            printf("}\n");
            return 0;
        }
    }
    return fail_json(404, "Order ID not found.");
}

static int cmd_admin_login(void) {
    const char *admins[] = {"Avijit", "Saikat", "Kinjal", "Ojaswi", "Soham"};
    char username[60], password[60];
    int i, valid = 0;

    read_stdin_str(username, sizeof(username));
    read_stdin_str(password, sizeof(password));

    for (i = 0; i < 5; i++) {
        if (strcmp(username, admins[i]) == 0) {
            valid = 1;
            break;
        }
    }
    if (valid && strcmp(password, "123098") == 0) {
        printf("{\"ok\":true,\"admin\":");
        print_json_str(username);
        printf("}\n");
        return 0;
    }
    return fail_json(401, "Incorrect admin name or password.");
}

static int cmd_admin_overview(void) {
    char today[20];
    int i, sales_count = 0;
    float revenue = 0.0f;
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    strftime(today, sizeof(today), "%Y-%m-%d", t);

    for (i = 0; i < orderCount; i++) {
        if (strcmp(orders[i].date, today) == 0 && strcmp(orders[i].status, "Cancelled") != 0) {
            sales_count++;
            revenue += orders[i].total;
        }
    }

    printf("{\"foods\":[");
    for (i = 0; i < foodCount; i++) {
        if (i > 0) putchar(',');
        print_food_json(&foods[i]);
    }
    printf("],\"customers\":[");
    for (i = 0; i < customerCount; i++) {
        if (i > 0) putchar(',');
        print_customer_json(&customers[i]);
    }
    printf("],\"orders\":[");
    for (i = orderCount - 1; i >= 0; i--) {
        if (i < orderCount - 1) putchar(',');
        print_order_json(&orders[i]);
    }
    printf("],\"salesReport\":{\"date\":");
    print_json_str(today);
    printf(",\"totalOrders\":%d,\"revenue\":%.2f}}\n", sales_count, revenue);
    return 0;
}

static int cmd_admin_add_food(void) {
    Food f;
    float price = 0.0f;
    if (foodCount >= MAX_FOODS) {
        return fail_json(400, "Food menu is full.");
    }
    read_stdin_str(f.name, sizeof(f.name));
    read_stdin_str(f.category, sizeof(f.category));
    if (f.name[0] == '\0' || f.category[0] == '\0') {
        return fail_json(400, "Food name and category are required.");
    }
    if (!read_stdin_float(&price) || price < 0.0f) {
        return fail_json(400, "Price must be a non-negative number.");
    }

    f.id = foodCount ? foods[foodCount - 1].id + 1 : 1;
    f.price = price;
    f.available = 1;
    foods[foodCount++] = f;
    saveData();

    printf("{\"food\":");
    print_food_json(&f);
    printf("}\n");
    return 0;
}

static int cmd_admin_update_food(void) {
    int id = 0, idx, has_price = 0, has_avail = 0, avail = 1;
    float price = 0.0f;

    if (!read_stdin_int(&id)) {
        return fail_json(400, "Invalid food ID.");
    }
    idx = findFoodById(id);
    if (idx < 0) {
        return fail_json(404, "Food item not found.");
    }
    if (!read_stdin_int(&has_price) || !read_stdin_float(&price) ||
        !read_stdin_int(&has_avail) || !read_stdin_int(&avail)) {
        return fail_json(400, "Invalid update payload.");
    }
    if (has_price) {
        if (price < 0.0f) return fail_json(400, "Price must be non-negative.");
        foods[idx].price = price;
    }
    if (has_avail) {
        foods[idx].available = avail ? 1 : 0;
    }
    saveData();

    printf("{\"food\":");
    print_food_json(&foods[idx]);
    printf("}\n");
    return 0;
}

static int cmd_admin_remove_food(void) {
    int id = 0, idx, i;
    if (!read_stdin_int(&id)) {
        return fail_json(400, "Invalid food ID.");
    }
    idx = findFoodById(id);
    if (idx < 0) {
        return fail_json(404, "Food item not found.");
    }
    for (i = idx; i < foodCount - 1; i++) {
        foods[i] = foods[i + 1];
    }
    foodCount--;
    saveData();
    printf("{\"removed\":%d}\n", id);
    return 0;
}

static int cmd_admin_sort_menu(void) {
    int i, j;
    Food temp;
    for (i = 0; i < foodCount - 1; i++) {
        for (j = 0; j < foodCount - i - 1; j++) {
            if (foods[j].price > foods[j + 1].price) {
                temp = foods[j];
                foods[j] = foods[j + 1];
                foods[j + 1] = temp;
            }
        }
    }
    saveData();
    return cmd_menu(1);
}

static int cmd_admin_order_status(void) {
    int id = 0, i;
    char status[20];
    if (!read_stdin_int(&id)) {
        return fail_json(400, "Invalid order ID.");
    }
    read_stdin_str(status, sizeof(status));
    if (strcmp(status, "Pending") != 0 &&
        strcmp(status, "Processing") != 0 &&
        strcmp(status, "Completed") != 0 &&
        strcmp(status, "Cancelled") != 0) {
        return fail_json(400, "Invalid status.");
    }

    for (i = 0; i < orderCount; i++) {
        if (orders[i].id == id) {
            strcpy(orders[i].status, status);
            saveData();
            printf("{\"order\":");
            print_order_json(&orders[i]);
            printf("}\n");
            return 0;
        }
    }
    return fail_json(404, "Order not found.");
}

int main(int argc, char **argv) {
    const char *cmd;
    if (argc < 2) {
        return night_spice_cli_main();
    }
    cmd = argv[1];
    if (strcmp(cmd, "--cli") == 0) {
        return night_spice_cli_main();
    }

    loadData();
    seedMenu();

    if (strcmp(cmd, "menu") == 0) {
        int all = (argc >= 3 && strcmp(argv[2], "all") == 0);
        return cmd_menu(all);
    }
    if (strcmp(cmd, "place-order") == 0) return cmd_place_order();
    if (strcmp(cmd, "track-order") == 0) return cmd_track_order();
    if (strcmp(cmd, "history") == 0) return cmd_history();
    if (strcmp(cmd, "cancel-order") == 0) return cmd_cancel_order();
    if (strcmp(cmd, "admin-login") == 0) return cmd_admin_login();
    if (strcmp(cmd, "admin-overview") == 0) return cmd_admin_overview();
    if (strcmp(cmd, "admin-add-food") == 0) return cmd_admin_add_food();
    if (strcmp(cmd, "admin-update-food") == 0) return cmd_admin_update_food();
    if (strcmp(cmd, "admin-remove-food") == 0) return cmd_admin_remove_food();
    if (strcmp(cmd, "admin-sort-menu") == 0) return cmd_admin_sort_menu();
    if (strcmp(cmd, "admin-order-status") == 0) return cmd_admin_order_status();

    return fail_json(400, "Unknown bridge command.");
}
