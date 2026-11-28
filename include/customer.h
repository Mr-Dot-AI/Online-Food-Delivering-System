#ifndef CUSTOMER_H
#define CUSTOMER_H

#include "types.h"
#include <stdbool.h>
#include <stddef.h>

/* Lifecycle */
void customer_table_init(CustomerTable *table);
void customer_table_free(CustomerTable *table);

/* Lookup and Registration (Hash Table with Separate Chaining) */
Customer *customer_find_by_phone(const CustomerTable *table, const char *phone);
Customer *customer_find_by_id(const CustomerTable *table, int customer_id);
size_t customer_search_by_name(const CustomerTable *table, const char *name_query,
                               Customer **results, size_t max_results);
Customer *customer_register_or_get(CustomerTable *table, const char *name,
                                  const char *phone, const char *address);
Customer *customer_insert_loaded(CustomerTable *table, int customer_id,
                                 const char *name, const char *phone,
                                 const char *address, double total_spent,
                                 const int *order_ids, size_t order_count);

/* Order history tracking */
bool customer_add_order(Customer *customer, int order_id, double amount);
void customer_adjust_spent(Customer *customer, double delta);
int customer_get_completed_or_active_count(const Customer *customer,
                                           const OrderManager *om);

/* Display */
void customer_print_all(const CustomerTable *table);

#endif /* CUSTOMER_H */
