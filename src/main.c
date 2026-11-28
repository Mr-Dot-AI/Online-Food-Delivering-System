#include "customer.h"
#include "menu.h"
#include "order.h"
#include "storage.h"
#include "ui.h"

int main(void) {
    MenuList menu;
    CustomerTable customers;
    OrderManager order_manager;

    menu_init(&menu);
    customer_table_init(&customers);
    order_manager_init(&order_manager);

    storage_load_all(&menu, &customers, &order_manager);
    ui_run(&menu, &customers, &order_manager);

    order_manager_free(&order_manager);
    customer_table_free(&customers);
    menu_free(&menu);

    return 0;
}
