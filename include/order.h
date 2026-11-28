#ifndef ORDER_H
#define ORDER_H

#include "types.h"
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    int item_id;
    int quantity;
} CartSelection;

/* Lifecycle */
void order_manager_init(OrderManager *om);
void order_manager_free(OrderManager *om);
void order_manager_rebuild_queues(OrderManager *om);

/* Policy management */
void order_set_policy(OrderManager *om, ProcessingPolicy policy);
ProcessingPolicy order_get_policy(const OrderManager *om);

/* Billing calculation */
void order_calculate_bill(Order *order, int prior_valid_orders);

/* Order operations */
int order_place(OrderManager *om, MenuList *menu, Customer *customer,
                const CartSelection *selections, int selection_count,
                OrderType order_type, OrderPriority priority,
                const char *promo_code);

Order *order_find_by_id(const OrderManager *om, int order_id);
Order *order_process_next(OrderManager *om);
bool order_update_status(OrderManager *om, int order_id, OrderStatus new_status);
bool order_cancel(OrderManager *om, CustomerTable *customers, int order_id);

/* Display & Reporting */
void order_print_summary(const Order *order);
void order_print_all(const OrderManager *om);
void order_print_pending(const OrderManager *om);
void order_print_active(const OrderManager *om);
void order_print_customer_history(const OrderManager *om, const Customer *customer);
void order_compute_daily_report(const OrderManager *om, const char *date_str,
                                DailySalesReport *report);
void order_print_daily_report(const DailySalesReport *report);

#endif /* ORDER_H */
