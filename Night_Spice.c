/*
 * ONLINE FOOD ORDERING SYSTEM
 * Mini Project: PCC-CS391
 * Features: Admin panel, food availability, customer records,
 * ordering, billing, order history, file handling and sales report.
 * Compile: gcc online_food_ordering.c -o food
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_FOODS 100
#define MAX_CUSTOMERS 500
#define MAX_ORDERS 1000
#define MAX_ORDER_ITEMS 20
#define NAME_LEN 60
#define CAT_LEN 40
#define PHONE_LEN 20
#define ADDRESS_LEN 160
#define EMAIL_LEN 80

#define MENU_FILE "menu.dat"
#define CUSTOMER_FILE "customers.dat"
#define ORDER_FILE "orders.dat"

typedef struct {
    int id;
    char name[NAME_LEN];
    char category[CAT_LEN];
    float price;
    int available; /* 1 = Available, 0 = Unavailable */
} Food;

typedef struct {
    int id;
    char name[NAME_LEN];
    char phone[PHONE_LEN];
    char address[ADDRESS_LEN];
    char email[EMAIL_LEN];
} Customer;

typedef struct {
    int foodId;
    char foodName[NAME_LEN];
    int quantity;
    float price;
} OrderedItem;

typedef struct {
    int id;
    int customerId;
    char customerPhone[PHONE_LEN];
    OrderedItem items[MAX_ORDER_ITEMS];
    int itemCount;
    float subtotal;
    float discount;
    float extraCharge;
    float total;
    char date[20];
    char status[20]; /* Pending, Processing, Completed, Cancelled */
} Order;

Food foods[MAX_FOODS];
Customer customers[MAX_CUSTOMERS];
Order orders[MAX_ORDERS];
int foodCount = 0, customerCount = 0, orderCount = 0;

void readLine(const char *prompt, char *buffer, int size) {
    int ch;
    printf("%s", prompt);
    if (fgets(buffer, size, stdin) == NULL) {
        buffer[0] = '\0';
        return;
    }
    buffer[strcspn(buffer, "\n")] = '\0';
    if (strchr(buffer, '\0') == buffer + size - 1) {
        while ((ch = getchar()) != '\n' && ch != EOF) {}
    }
}

int readInt(const char *prompt) {
    char line[100], *end;
    long value;
    while (1) {
        readLine(prompt, line, sizeof(line));
        value = strtol(line, &end, 10);
        while (*end == ' ' || *end == '\t') end++;
        if (end != line && *end == '\0') return (int)value;
        printf("Invalid input. Please enter a whole number.\n");
    }
}

float readFloat(const char *prompt) {
    char line[100], *end;
    float value;
    while (1) {
        readLine(prompt, line, sizeof(line));
        value = strtof(line, &end);
        while (*end == ' ' || *end == '\t') end++;
        if (end != line && *end == '\0' && value >= 0) return value;
        printf("Invalid amount. Please enter a non-negative number.\n");
    }
}

void saveData(void) {
    FILE *fp;
    fp = fopen(MENU_FILE, "wb");
    if (fp) { fwrite(&foodCount, sizeof(int), 1, fp); fwrite(foods, sizeof(Food), foodCount, fp); fclose(fp); }
    else printf("Warning: Could not save menu data.\n");

    fp = fopen(CUSTOMER_FILE, "wb");
    if (fp) { fwrite(&customerCount, sizeof(int), 1, fp); fwrite(customers, sizeof(Customer), customerCount, fp); fclose(fp); }
    else printf("Warning: Could not save customer data.\n");

    fp = fopen(ORDER_FILE, "wb");
    if (fp) { fwrite(&orderCount, sizeof(int), 1, fp); fwrite(orders, sizeof(Order), orderCount, fp); fclose(fp); }
    else printf("Warning: Could not save order data.\n");
}

void loadData(void) {
    FILE *fp;
    int count;
    fp = fopen(MENU_FILE, "rb");
    if (fp) {
        if (fread(&count, sizeof(int), 1, fp) == 1 && count >= 0 && count <= MAX_FOODS) {
            foodCount = count; fread(foods, sizeof(Food), foodCount, fp);
        }
        fclose(fp);
    }
    fp = fopen(CUSTOMER_FILE, "rb");
    if (fp) {
        if (fread(&count, sizeof(int), 1, fp) == 1 && count >= 0 && count <= MAX_CUSTOMERS) {
            customerCount = count; fread(customers, sizeof(Customer), customerCount, fp);
        }
        fclose(fp);
    }
    fp = fopen(ORDER_FILE, "rb");
    if (fp) {
        if (fread(&count, sizeof(int), 1, fp) == 1 && count >= 0 && count <= MAX_ORDERS) {
            orderCount = count; fread(orders, sizeof(Order), orderCount, fp);
        }
        fclose(fp);
    }
}

void seedMenu(void) {
    if (foodCount != 0) return;
    Food initial[] = {
        {1, "Veg Burger", "Fast Food", 80, 1},
        {2, "Chicken Burger", "Fast Food", 120, 1},
        {3, "Margherita Pizza", "Pizza", 180, 1},
        {4, "Chicken Pizza", "Pizza", 250, 1},
        {5, "Veg Fried Rice", "Chinese", 130, 1},
        {6, "Chicken Noodles", "Chinese", 150, 1},
        {7, "Paneer Roll", "Rolls", 90, 1},
        {8, "Cold Coffee", "Beverages", 70, 1}
    };
    foodCount = (int)(sizeof(initial) / sizeof(initial[0]));
    memcpy(foods, initial, sizeof(initial));
    saveData();
}

int findFoodById(int id) {
    int i;
    for (i = 0; i < foodCount; i++) if (foods[i].id == id) return i;
    return -1;
}

int findCustomerByPhone(const char *phone) {
    int i;
    for (i = 0; i < customerCount; i++)
        if (strcmp(customers[i].phone, phone) == 0) return i;
    return -1;
}

int nextOrderId(void) {
    int i, maxId = 1000;
    for (i = 0; i < orderCount; i++)
        if (orders[i].id > maxId) maxId = orders[i].id;
    return maxId + 1;
}

void readRequiredLine(const char *prompt, char *buffer, int size) {
    do {
        readLine(prompt, buffer, size);
        if (buffer[0] == '\0') printf("This field is required. Please enter a value.\n");
    } while (buffer[0] == '\0');
}

void displayMenu(int onlyAvailable) {
    int i, shown = 0;
    printf("\n%-5s %-25s %-15s %-12s %-15s\n", "ID", "FOOD NAME", "CATEGORY", "PRICE (Rs.)", "AVAILABILITY");
    printf("----------------------------------------------------------------------------\n");
    for (i = 0; i < foodCount; i++) {
        if (onlyAvailable && !foods[i].available) continue;
        printf("%-5d %-25s %-15s %-12.2f %-15s\n", foods[i].id, foods[i].name,
               foods[i].category, foods[i].price, foods[i].available ? "Available" : "Unavailable");
        shown++;
    }
    if (!shown) printf("No food items to display.\n");
}

void addFood(void) {
    Food f;
    if (foodCount >= MAX_FOODS) { printf("Food menu is full.\n"); return; }
    f.id = foodCount ? foods[foodCount - 1].id + 1 : 1;
    readLine("Enter food name: ", f.name, sizeof(f.name));
    readLine("Enter category: ", f.category, sizeof(f.category));
    f.price = readFloat("Enter price (Rs.): ");
    f.available = 1;
    foods[foodCount++] = f;
    saveData();
    printf("Food item added successfully. Item ID: %d\n", f.id);
}

void removeFood(void) {
    int id = readInt("Enter food ID to remove: ");
    int index = findFoodById(id), i;
    if (index < 0) { printf("Food item not found.\n"); return; }
    for (i = index; i < foodCount - 1; i++) foods[i] = foods[i + 1];
    foodCount--;
    saveData();
    printf("Food item removed successfully.\n");
}

void updateFoodPrice(void) {
    int id = readInt("Enter food ID: ");
    int index = findFoodById(id);
    if (index < 0) { printf("Food item not found.\n"); return; }
    printf("Current price: Rs. %.2f\n", foods[index].price);
    foods[index].price = readFloat("Enter new price: Rs. ");
    saveData();
    printf("Price updated successfully.\n");
}

void changeAvailability(void) {
    int id = readInt("Enter food ID: ");
    int index = findFoodById(id), choice;
    if (index < 0) { printf("Food item not found.\n"); return; }
    printf("%s is currently %s.\n", foods[index].name, foods[index].available ? "Available" : "Unavailable");
    printf("1. Mark Available\n2. Mark Unavailable\n");
    choice = readInt("Choose option: ");
    if (choice == 1) foods[index].available = 1;
    else if (choice == 2) foods[index].available = 0;
    else { printf("Invalid choice.\n"); return; }
    saveData();
    printf("Food availability updated.\n");
}

void searchFood(void) {
    char key[NAME_LEN];
    int i, found = 0;
    readLine("Enter food name or category to search: ", key, sizeof(key));
    printf("\nSearch results:\n");
    for (i = 0; i < foodCount; i++) {
        if (strstr(foods[i].name, key) || strstr(foods[i].category, key)) {
            printf("ID: %d | %s | %s | Rs. %.2f | %s\n", foods[i].id, foods[i].name,
                   foods[i].category, foods[i].price, foods[i].available ? "Available" : "Unavailable");
            found = 1;
        }
    }
    if (!found) printf("No matching food item found.\n");
}

void sortFoodByPrice(void) {
    int i, j;
    Food temp;
    for (i = 0; i < foodCount - 1; i++)
        for (j = 0; j < foodCount - i - 1; j++)
            if (foods[j].price > foods[j + 1].price) {
                temp = foods[j]; foods[j] = foods[j + 1]; foods[j + 1] = temp;
            }
    saveData();
    printf("Menu sorted by price (low to high).\n");
    displayMenu(0);
}

void printReceipt(const Order *o) {
    int i;
    printf("\n==================== ORDER RECEIPT ====================\n");
    printf("Order ID: %d\nDate: %s\n", o->id, o->date);
    {
        int customerIndex = -1, c;
        for (c = 0; c < customerCount; c++)
            if (customers[c].id == o->customerId) { customerIndex = c; break; }
        if (customerIndex >= 0) {
            printf("Customer name: %s\n", customers[customerIndex].name);
            printf("Phone number: %s\n", customers[customerIndex].phone);
            printf("Address: %s\n", customers[customerIndex].address);
        } else {
            printf("Phone number: %s\n", o->customerPhone);
        }
    }
    printf("--------------------------------------------------------\n");
    printf("%-24s %8s %10s %12s\n", "Food", "Qty", "Price", "Amount");
    for (i = 0; i < o->itemCount; i++)
        printf("%-24s %8d %10.2f %12.2f\n", o->items[i].foodName, o->items[i].quantity,
               o->items[i].price, o->items[i].price * o->items[i].quantity);
    printf("--------------------------------------------------------\n");
    printf("Subtotal:                         Rs. %10.2f\n", o->subtotal);
    printf("Discount:                         Rs. %10.2f\n", o->discount);
    printf("Additional charge:                Rs. %10.2f\n", o->extraCharge);
    printf("TOTAL:                            Rs. %10.2f\n", o->total);
    printf("Status: %s\n", o->status);
    printf("========================================================\n");
}

void collectCustomer(int *customerIndex) {
    char phone[PHONE_LEN];
    int index;

    printf("\n--- CUSTOMER DETAILS FOR BILLING ---\n");
    readRequiredLine("Enter customer phone number: ", phone, sizeof(phone));
    /* Name and address are collected for every order for billing. */
    {
        char name[NAME_LEN], address[ADDRESS_LEN], email[EMAIL_LEN];
        readRequiredLine("Enter customer full name: ", name, sizeof(name));
        readRequiredLine("Enter complete address: ", address, sizeof(address));
        index = findCustomerByPhone(phone);
        if (index >= 0) {
            strcpy(customers[index].name, name);
            strcpy(customers[index].address, address);
            printf("Existing customer record found and billing details updated.\n");
        } else {
            if (customerCount >= MAX_CUSTOMERS) {
                printf("Customer database is full.\n");
                *customerIndex = -1;
                return;
            }
            index = customerCount++;
            customers[index].id = customerCount;
            strcpy(customers[index].phone, phone);
            strcpy(customers[index].name, name);
            strcpy(customers[index].address, address);
            email[0] = '\0';
            readLine("Enter email (optional): ", email, sizeof(email));
            strcpy(customers[index].email, email);
        }
    }
    saveData();
    *customerIndex = index;
}

void placeOrder(void) {
    Order o;
    int customerIndex, id, qty, index, i;
    char choice = 'n';
    if (orderCount >= MAX_ORDERS) { printf("Order storage is full.\n"); return; }
    displayMenu(1);
    if (foodCount == 0) return;
    collectCustomer(&customerIndex);
    if (customerIndex < 0) return;
    memset(&o, 0, sizeof(o));
    o.id = nextOrderId();
    o.customerId = customers[customerIndex].id;
    strcpy(o.customerPhone, customers[customerIndex].phone);
    strcpy(o.status, "Pending");
    {
        time_t now = time(NULL);
        struct tm *t = localtime(&now);
        strftime(o.date, sizeof(o.date), "%Y-%m-%d", t);
    }
    do {
        if (o.itemCount >= MAX_ORDER_ITEMS) { printf("Maximum items per order reached.\n"); break; }
        id = readInt("Enter food ID to add (0 to finish): ");
        if (id == 0) break;
        index = findFoodById(id);
        if (index < 0) { printf("Invalid food ID.\n"); continue; }
        if (!foods[index].available) { printf("Sorry, this food is currently unavailable.\n"); continue; }
        qty = readInt("Enter quantity: ");
        if (qty <= 0) { printf("Quantity must be greater than zero.\n"); continue; }
        /* Merge duplicate selections into one receipt line. */
        for (i = 0; i < o.itemCount && o.items[i].foodId != id; i++) {}
        if (i < o.itemCount) o.items[i].quantity += qty;
        else {
            o.items[o.itemCount].foodId = id;
            strcpy(o.items[o.itemCount].foodName, foods[index].name);
            o.items[o.itemCount].price = foods[index].price;
            o.items[o.itemCount].quantity = qty;
            o.itemCount++;
        }
        printf("Item added.\n");
        {
            char ans[10];
            readLine("Add another item? (y/n): ", ans, sizeof(ans));
            choice = ans[0];
        }
    } while (choice == 'y' || choice == 'Y');
    if (o.itemCount == 0) { printf("No items selected. Order not placed.\n"); return; }
    for (i = 0; i < o.itemCount; i++) o.subtotal += o.items[i].price * o.items[i].quantity;
    o.discount = (o.subtotal >= 500.0f) ? o.subtotal * 0.05f : 0.0f;
    o.extraCharge = 0.0f; /* Add delivery/tax charge here if required. */
    o.total = o.subtotal - o.discount + o.extraCharge;
    orders[orderCount++] = o;
    saveData();
    printReceipt(&o);
    printf("Order placed successfully! Please note your Order ID: %d\n", o.id);
}

void viewCustomerHistory(void) {
    char phone[PHONE_LEN];
    int i, j, found = 0;
    readLine("Enter customer phone number: ", phone, sizeof(phone));
    for (i = 0; i < orderCount; i++) {
        if (strcmp(orders[i].customerPhone, phone) == 0) {
            printReceipt(&orders[i]); found = 1;
        }
    }
    if (!found) printf("No order history found for this phone number.\n");
    (void)j;
}

void trackOrder(void) {
    int id, i;
    char phone[PHONE_LEN];
    id = readInt("Enter your Order ID (starting from 1001): ");
    readRequiredLine("Enter the phone number used for this order: ", phone, sizeof(phone));
    for (i = 0; i < orderCount; i++) {
        if (orders[i].id == id) {
            if (strcmp(phone, orders[i].customerPhone) != 0) {
                printf("Phone number does not match this order.\n");
                return;
            }
            printf("\nOrder tracking result: %s\n", orders[i].status);
            printReceipt(&orders[i]);
            return;
        }
    }
    printf("Order ID not found.\n");
}

void cancelOrder(void) {
    int id, i;
    id = readInt("Enter your Order ID: ");
    for (i = 0; i < orderCount; i++) {
        if (orders[i].id == id) {
            char phone[PHONE_LEN];
            readLine("Enter the phone number used for this order: ", phone, sizeof(phone));
            if (strcmp(phone, orders[i].customerPhone) != 0) { printf("Phone number does not match.\n"); return; }
            if (strcmp(orders[i].status, "Pending") != 0) { printf("Only pending orders can be cancelled.\n"); return; }
            strcpy(orders[i].status, "Cancelled");
            saveData();
            printf("Order cancelled successfully.\n");
            return;
        }
    }
    printf("Order ID not found.\n");
}

void viewAllCustomers(void) {
    int i;
    printf("\n%-6s %-22s %-18s %-30s %-25s\n", "ID", "NAME", "PHONE", "ADDRESS", "EMAIL");
    printf("---------------------------------------------------------------------------------------------------------------\n");
    for (i = 0; i < customerCount; i++)
        printf("%-6d %-22s %-18s %-30.30s %-25.25s\n", customers[i].id, customers[i].name,
               customers[i].phone, customers[i].address, customers[i].email);
    if (!customerCount) printf("No customer records found.\n");
}

void viewOrders(void) {
    int i;
    printf("\n%-8s %-18s %-14s %-14s %-12s\n", "ORDER", "PHONE", "DATE", "TOTAL(Rs.)", "STATUS");
    printf("--------------------------------------------------------------------------\n");
    for (i = 0; i < orderCount; i++)
        printf("%-8d %-18s %-14s %-14.2f %-12s\n", orders[i].id, orders[i].customerPhone,
               orders[i].date, orders[i].total, orders[i].status);
    if (!orderCount) printf("No orders found.\n");
}

void updateOrderStatus(void) {
    int id, i, choice;
    id = readInt("Enter Order ID: ");
    for (i = 0; i < orderCount; i++) {
        if (orders[i].id == id) {
            printf("1. Pending\n2. Processing\n3. Completed\n4. Cancelled\n");
            choice = readInt("Select new status: ");
            switch (choice) {
                case 1: strcpy(orders[i].status, "Pending"); break;
                case 2: strcpy(orders[i].status, "Processing"); break;
                case 3: strcpy(orders[i].status, "Completed"); break;
                case 4: strcpy(orders[i].status, "Cancelled"); break;
                default: printf("Invalid choice.\n"); return;
            }
            saveData();
            printf("Order status updated.\n");
            return;
        }
    }
    printf("Order not found.\n");
}

void dailySalesReport(void) {
    char today[20];
    int i, count = 0;
    float revenue = 0.0f;
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    strftime(today, sizeof(today), "%Y-%m-%d", t);
    for (i = 0; i < orderCount; i++) {
        if (strcmp(orders[i].date, today) == 0 && strcmp(orders[i].status, "Cancelled") != 0) {
            count++;
            revenue += orders[i].total;
        }
    }
    printf("\n========== DAILY SALES REPORT ==========\n");
    printf("Date: %s\nTotal orders (excluding cancelled): %d\nRevenue: Rs. %.2f\n", today, count, revenue);
    printf("========================================\n");
}

int adminLogin(void) {
    char username[40], password[40];
    const char *admins[] = {"Avijit", "Saikat", "Kinjal", "Ojaswi", "Soham"};
    int i, validAdmin = 0;
    readLine("Admin name: ", username, sizeof(username));
    readLine("Admin password: ", password, sizeof(password));
    for (i = 0; i < 5; i++)
        if (strcmp(username, admins[i]) == 0) { validAdmin = 1; break; }
    if (validAdmin && strcmp(password, "123098") == 0) {
        printf("Welcome, %s!\n", username);
        return 1;
    }
    printf("Incorrect admin name or password.\n");
    return 0;
}

void adminPanel(void) {
    int choice;
    if (!adminLogin()) return;
    do {
        printf("\n============== ADMIN PANEL ==============\n");
        printf("1. Display complete food menu\n2. Add food item\n3. Remove food item\n");
        printf("4. Update food price\n5. Manage food availability\n6. Search food\n");
        printf("7. Sort food by price\n8. View all customers\n9. View all orders\n");
        printf("10. Update order status\n11. Daily sales report\n0. Logout\n");
        choice = readInt("Enter choice: ");
        switch (choice) {
            case 1: displayMenu(0); break;
            case 2: addFood(); break;
            case 3: removeFood(); break;
            case 4: updateFoodPrice(); break;
            case 5: changeAvailability(); break;
            case 6: searchFood(); break;
            case 7: sortFoodByPrice(); break;
            case 8: viewAllCustomers(); break;
            case 9: viewOrders(); break;
            case 10: updateOrderStatus(); break;
            case 11: dailySalesReport(); break;
            case 0: printf("Admin logged out.\n"); break;
            default: printf("Invalid choice.\n");
        }
    } while (choice != 0);
}

void customerPanel(void) {
    int choice;
    do {
        printf("\n============= CUSTOMER PANEL =============\n");
        printf("1. View available food menu\n2. Search food\n3. Sort food by price\n");
        printf("4. Place order\n5. View previous order history\n6. Cancel pending order\n");
        printf("7. Track order using Order ID\n0. Back\n");
        choice = readInt("Enter choice: ");
        switch (choice) {
            case 1: displayMenu(1); break;
            case 2: searchFood(); break;
            case 3: sortFoodByPrice(); break;
            case 4: placeOrder(); break;
            case 5: viewCustomerHistory(); break;
            case 6: cancelOrder(); break;
            case 7: trackOrder(); break;
            case 0: break;
            default: printf("Invalid choice.\n");
        }
    } while (choice != 0);
}

int main(void) {
    int choice;
    loadData();
    seedMenu();
    printf("\n================================================\n");
    printf("          NIGHT SPICES\n");

    printf("================================================\n");
    do {
        printf("\n================ MAIN MENU ================\n");
        printf("1. Customer Panel\n2. Admin Panel\n0. Exit\n");
        choice = readInt("Enter your choice: ");
        switch (choice) {
            case 1: customerPanel(); break;
            case 2: adminPanel(); break;
            case 0: saveData(); printf("Thank you for using our system!\n"); break;
            default: printf("Invalid choice. Please try again.\n");
        }
    } while (choice != 0);
    return 0;
}

