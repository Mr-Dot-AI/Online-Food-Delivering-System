#include "customer.h"
#include "menu.h"
#include "order.h"
#include "storage.h"
#include "utils.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool approx_eq(double a, double b) {
    return fabs(a - b) < 1e-6;
}

static void test_menu_operations_sort_and_search(void) {
    MenuList menu;
    menu_init(&menu);

    int id1 = menu_add_item(&menu, "Garlic Bread", "Starters", 5.50, true);
    int id2 = menu_add_item(&menu, "Truffle Pasta", "Mains", 18.00, true);
    int id3 = menu_add_item(&menu, "Old Soda", "Beverages", 2.00, false);
    int id4 = menu_add_item(&menu, "Margherita Pizza", "Pizza", 12.00, true);
    assert(id1 > 0 && id2 > id1 && id3 > id2 && id4 > id3);
    assert(menu.count == 4);

    /* Merge Sort ascending by price */
    menu_sort(&menu, SORT_BY_PRICE_ASC);
    assert(approx_eq(menu.items[0].price, 2.00));
    assert(approx_eq(menu.items[1].price, 5.50));
    assert(approx_eq(menu.items[2].price, 12.00));
    assert(approx_eq(menu.items[3].price, 18.00));

    /* Merge Sort descending by price */
    menu_sort(&menu, SORT_BY_PRICE_DESC);
    assert(approx_eq(menu.items[0].price, 18.00));
    assert(approx_eq(menu.items[3].price, 2.00));

    /* Binary Search by ID (auto-sorts by ID when needed) */
    MenuItem *found = menu_find_by_id(&menu, id2);
    assert(found != NULL);
    assert(strcmp(found->name, "Truffle Pasta") == 0);
    assert(menu_find_by_id(&menu, 99999) == NULL);

    /* Update price & availability */
    assert(menu_update_price(&menu, id1, 6.00));
    assert(approx_eq(menu_find_by_id(&menu, id1)->price, 6.00));

    /* Search by name (case-insensitive) */
    MenuItem results[10];
    size_t n = menu_search_by_name(&menu, "pizza", results, 10, true);
    assert(n == 1 && results[0].id == id4);

    /* Unavailable item hidden when only_available == true */
    n = menu_search_by_category(&menu, "beverages", results, 10, true);
    assert(n == 0);
    n = menu_search_by_category(&menu, "beverages", results, 10, false);
    assert(n == 1 && results[0].id == id3);

    /* Cannot remove available item, CAN remove unavailable item */
    assert(!menu_remove_item_if_unavailable(&menu, id1));
    assert(menu_remove_item_if_unavailable(&menu, id3));
    assert(menu.count == 3);

    /* Bulk remove unavailable */
    int id5 = menu_add_item(&menu, "Expired Cake", "Desserts", 4.00, false);
    assert(id5 > 0);
    assert(menu_remove_all_unavailable(&menu) == 1);
    assert(menu.count == 3);

    menu_free(&menu);
    printf("[PASS] test_menu_operations_sort_and_search\n");
}

static void test_billing_and_customer_loyalty(void) {
    MenuList menu;
    CustomerTable customers;
    OrderManager om;

    menu_init(&menu);
    customer_table_init(&customers);
    order_manager_init(&om);

    int pizza = menu_add_item(&menu, "Pizza", "Pizza", 20.00, true);
    int tea = menu_add_item(&menu, "Tea", "Beverages", 5.00, true);

    Customer *alice = customer_register_or_get(&customers, "Alice", "555-0101", "10 Main St");
    assert(alice != NULL);
    assert(customer_find_by_phone(&customers, "555-0101") == alice);

    /* Order 1: 1 x Pizza ($20), Delivery (<$40 -> +$4 delivery, +$1 pkg), Promo SAVE10 (10%) */
    CartSelection c1[] = {{pizza, 1}};
    int oid1 = order_place(&om, &menu, alice, c1, 1,
                           ORDER_TYPE_DELIVERY, PRIORITY_STANDARD, "SAVE10");
    assert(oid1 > 0);
    Order *o1 = order_find_by_id(&om, oid1);
    assert(o1 != NULL);
    /* subtotal=20, discount=2, taxable=18, tax=0.90, pkg=1, deliv=4 -> total=23.90 */
    assert(approx_eq(o1->subtotal, 20.00));
    assert(approx_eq(o1->discount_amount, 2.00));
    assert(approx_eq(o1->tax_amount, 0.90));
    assert(approx_eq(o1->packaging_charge, 1.00));
    assert(approx_eq(o1->delivery_charge, 4.00));
    assert(approx_eq(o1->total_amount, 23.90));

    /* Order 2: 3 x Pizza ($60 -> 10% bulk discount, free delivery >= $40, +$1 pkg) */
    CartSelection c2[] = {{pizza, 3}};
    int oid2 = order_place(&om, &menu, alice, c2, 1,
                           ORDER_TYPE_DELIVERY, PRIORITY_STANDARD, "");
    Order *o2 = order_find_by_id(&om, oid2);
    /* subtotal=60, disc=6 (10%), taxable=54, tax=2.70, pkg=1, deliv=0 -> total=57.70 */
    assert(approx_eq(o2->discount_amount, 6.00));
    assert(approx_eq(o2->delivery_charge, 0.00));
    assert(approx_eq(o2->total_amount, 57.70));

    /* Order 3: Alice now has 2 prior valid orders -> qualifies for +5% Loyalty discount! */
    CartSelection c3[] = {{tea, 2}}; /* subtotal = $10, Dine-in, Express (+$3) */
    int oid3 = order_place(&om, &menu, alice, c3, 1,
                           ORDER_TYPE_DINE_IN, PRIORITY_EXPRESS, "");
    Order *o3 = order_find_by_id(&om, oid3);
    /* subtotal=10, loyalty=5% (0.50), taxable=9.50, tax=0.475, express=3 -> 12.975 */
    assert(approx_eq(o3->discount_amount, 0.50));
    assert(approx_eq(o3->express_charge, 3.00));
    assert(approx_eq(o3->total_amount, 12.975));
    assert(alice->order_count == 3);

    order_manager_free(&om);
    customer_table_free(&customers);
    menu_free(&menu);
    printf("[PASS] test_billing_and_customer_loyalty\n");
}

static void test_policies_status_and_cancellation(void) {
    MenuList menu;
    CustomerTable customers;
    OrderManager om;

    menu_init(&menu);
    customer_table_init(&customers);
    order_manager_init(&om);

    int item = menu_add_item(&menu, "Burger", "Burgers", 10.00, true);
    Customer *c1 = customer_register_or_get(&customers, "Bob", "111", "");
    Customer *c2 = customer_register_or_get(&customers, "Carol", "222", "");
    Customer *c3 = customer_register_or_get(&customers, "Dave", "333", "");

    CartSelection sel[] = {{item, 1}};
    int o1 = order_place(&om, &menu, c1, sel, 1, ORDER_TYPE_DINE_IN, PRIORITY_STANDARD, "");
    int o2 = order_place(&om, &menu, c2, sel, 1, ORDER_TYPE_DINE_IN, PRIORITY_EXPRESS, "");
    int o3 = order_place(&om, &menu, c3, sel, 1, ORDER_TYPE_DINE_IN, PRIORITY_STANDARD, "");

    /* Test Priority Policy: o2 (EXPRESS) should come out first, then o1, then o3 */
    order_set_policy(&om, POLICY_PRIORITY);
    Order *first = order_process_next(&om);
    assert(first != NULL && first->order_id == o2);
    assert(first->status == STATUS_PREPARING);

    /* Cannot cancel an order already PREPARING */
    assert(!order_cancel(&om, &customers, o2));

    /* Update o2: PREPARING -> READY -> COMPLETED */
    assert(order_update_status(&om, o2, STATUS_READY));
    assert(order_update_status(&om, o2, STATUS_COMPLETED));
    assert(!order_update_status(&om, o2, STATUS_PREPARING)); /* finalized */

    /* Cancel eligible PENDING order o1 */
    double prev_spent = c1->total_spent;
    assert(prev_spent > 0.0);
    assert(order_cancel(&om, &customers, o1));
    assert(order_find_by_id(&om, o1)->status == STATUS_CANCELLED);
    assert(approx_eq(c1->total_spent, 0.0));

    /* Switch to FIFO: next pending must be o3 (o1 was cancelled, o2 was processed) */
    order_set_policy(&om, POLICY_FIFO);
    Order *next = order_process_next(&om);
    assert(next != NULL && next->order_id == o3);
    assert(order_process_next(&om) == NULL);

    /* Daily sales report verification */
    DailySalesReport report;
    order_compute_daily_report(&om, "ALL", &report);
    assert(report.total_orders == 3);
    assert(report.completed_orders == 1);
    assert(report.preparing_orders == 1);
    assert(report.cancelled_orders == 1);
    assert(report.pending_orders == 0);
    assert(approx_eq(report.total_revenue,
                     order_find_by_id(&om, o2)->total_amount +
                     order_find_by_id(&om, o3)->total_amount));

    order_manager_free(&om);
    customer_table_free(&customers);
    menu_free(&menu);
    printf("[PASS] test_policies_status_and_cancellation\n");
}

static void test_persistence_receipt_and_report(void) {
    MenuList menu;
    CustomerTable customers;
    OrderManager om;

    menu_init(&menu);
    customer_table_init(&customers);
    order_manager_init(&om);

    int item = menu_add_item(&menu, "Salmon Bowl", "Mains", 18.50, true);
    Customer *cust = customer_register_or_get(&customers, "Eve", "999-8888", "42 Oak Ave");
    CartSelection sel[] = {{item, 2}};
    int oid = order_place(&om, &menu, cust, sel, 1,
                          ORDER_TYPE_TAKEAWAY, PRIORITY_EXPRESS, "");
    assert(oid > 0);
    order_set_policy(&om, POLICY_PRIORITY);

    const char *test_menu_file = "data/test_menu.dat";
    const char *test_cust_file = "data/test_customers.dat";
    const char *test_ord_file  = "data/test_orders.dat";

    assert(storage_save_menu(&menu, test_menu_file));
    assert(storage_save_customers(&customers, test_cust_file));
    assert(storage_save_orders(&om, test_ord_file));

    char receipt_path[256];
    assert(storage_save_receipt(order_find_by_id(&om, oid),
                                receipt_path, sizeof(receipt_path)));
    FILE *rfp = fopen(receipt_path, "r");
    assert(rfp != NULL);
    fclose(rfp);

    DailySalesReport rep;
    order_compute_daily_report(&om, "ALL", &rep);
    char rep_path[256];
    assert(storage_save_daily_report(&rep, rep_path, sizeof(rep_path)));
    FILE *rep_fp = fopen(rep_path, "r");
    assert(rep_fp != NULL);
    fclose(rep_fp);

    /* Load into fresh structs and verify round-trip */
    MenuList m2;
    CustomerTable c2;
    OrderManager om2;
    menu_init(&m2);
    customer_table_init(&c2);
    order_manager_init(&om2);

    assert(storage_load_menu(&m2, test_menu_file));
    assert(storage_load_customers(&c2, test_cust_file));
    assert(storage_load_orders(&om2, test_ord_file));

    assert(m2.count == 1 && strcmp(m2.items[0].name, "Salmon Bowl") == 0);
    Customer *loaded_eve = customer_find_by_phone(&c2, "999-8888");
    assert(loaded_eve != NULL && loaded_eve->order_count == 1);
    assert(loaded_eve->order_ids[0] == oid);
    assert(om2.count == 1 && om2.active_policy == POLICY_PRIORITY);
    assert(om2.priority_heap.count == 1 && om2.fifo_queue.count == 1);

    /* Cleanup temp test files */
    remove(test_menu_file);
    remove(test_cust_file);
    remove(test_ord_file);
    remove(receipt_path);
    remove(rep_path);

    order_manager_free(&om2);
    customer_table_free(&c2);
    menu_free(&m2);
    order_manager_free(&om);
    customer_table_free(&customers);
    menu_free(&menu);
    printf("[PASS] test_persistence_receipt_and_report\n");
}

int main(void) {
    test_menu_operations_sort_and_search();
    test_billing_and_customer_loyalty();
    test_policies_status_and_cancellation();
    test_persistence_receipt_and_report();
    printf("\nAll tests passed successfully!\n");
    return 0;
}
