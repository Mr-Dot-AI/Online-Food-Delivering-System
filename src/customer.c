#include "customer.h"
#include "order.h"
#include "utils.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INITIAL_CUST_ORDER_CAP 8

static unsigned long hash_phone(const char *phone) {
    unsigned long hash = 5381;
    if (!phone) {
        return 0;
    }
    for (size_t i = 0; phone[i] != '\0'; i++) {
        unsigned char c = (unsigned char)phone[i];
        if (!isspace(c)) {
            hash = ((hash << 5) + hash) + (unsigned long)tolower(c);
        }
    }
    return hash % CUSTOMER_HASH_BUCKETS;
}

void customer_table_init(CustomerTable *table) {
    if (!table) return;
    for (size_t i = 0; i < CUSTOMER_HASH_BUCKETS; i++) {
        table->buckets[i] = NULL;
    }
    table->count = 0;
    table->next_customer_id = 1;
}

void customer_table_free(CustomerTable *table) {
    if (!table) return;
    for (size_t i = 0; i < CUSTOMER_HASH_BUCKETS; i++) {
        Customer *curr = table->buckets[i];
        while (curr) {
            Customer *next = curr->next;
            free(curr->order_ids);
            free(curr);
            curr = next;
        }
        table->buckets[i] = NULL;
    }
    table->count = 0;
    table->next_customer_id = 1;
}

Customer *customer_find_by_phone(const CustomerTable *table, const char *phone) {
    if (!table || !phone) return NULL;

    char clean_phone[MAX_PHONE_LEN];
    safe_strcpy(clean_phone, phone, sizeof(clean_phone));
    trim_whitespace(clean_phone);
    if (clean_phone[0] == '\0') return NULL;

    unsigned long idx = hash_phone(clean_phone);
    Customer *curr = table->buckets[idx];
    while (curr) {
        if (ci_strcmp(curr->phone, clean_phone) == 0) {
            return curr;
        }
        curr = curr->next;
    }
    return NULL;
}

Customer *customer_find_by_id(const CustomerTable *table, int customer_id) {
    if (!table || customer_id <= 0) return NULL;
    for (size_t i = 0; i < CUSTOMER_HASH_BUCKETS; i++) {
        Customer *curr = table->buckets[i];
        while (curr) {
            if (curr->customer_id == customer_id) {
                return curr;
            }
            curr = curr->next;
        }
    }
    return NULL;
}

size_t customer_search_by_name(const CustomerTable *table, const char *name_query,
                               Customer **results, size_t max_results) {
    if (!table || !name_query || !results || max_results == 0) return 0;
    size_t found = 0;
    for (size_t i = 0; i < CUSTOMER_HASH_BUCKETS && found < max_results; i++) {
        Customer *curr = table->buckets[i];
        while (curr && found < max_results) {
            if (ci_contains(curr->name, name_query)) {
                results[found++] = curr;
            }
            curr = curr->next;
        }
    }
    return found;
}

Customer *customer_insert_loaded(CustomerTable *table, int customer_id,
                                 const char *name, const char *phone,
                                 const char *address, double total_spent,
                                 const int *order_ids, size_t order_count) {
    if (!table || !name || !phone) return NULL;

    Customer *existing = customer_find_by_phone(table, phone);
    if (existing) {
        return existing;
    }

    Customer *node = calloc(1, sizeof(Customer));
    if (!node) return NULL;

    node->customer_id = customer_id;
    safe_strcpy(node->name, name, sizeof(node->name));
    safe_strcpy(node->phone, phone, sizeof(node->phone));
    safe_strcpy(node->address, address ? address : "", sizeof(node->address));
    trim_whitespace(node->name);
    trim_whitespace(node->phone);
    trim_whitespace(node->address);
    node->total_spent = total_spent;

    size_t cap = order_count > INITIAL_CUST_ORDER_CAP ? order_count : INITIAL_CUST_ORDER_CAP;
    node->order_ids = malloc(cap * sizeof(int));
    if (!node->order_ids) {
        free(node);
        return NULL;
    }
    node->order_capacity = cap;
    node->order_count = order_count;
    if (order_ids && order_count > 0) {
        memcpy(node->order_ids, order_ids, order_count * sizeof(int));
    }

    unsigned long idx = hash_phone(node->phone);
    node->next = table->buckets[idx];
    table->buckets[idx] = node;
    table->count++;

    if (customer_id >= table->next_customer_id) {
        table->next_customer_id = customer_id + 1;
    }
    return node;
}

Customer *customer_register_or_get(CustomerTable *table, const char *name,
                                  const char *phone, const char *address) {
    if (!table || !name || !phone) return NULL;

    char clean_name[MAX_NAME_LEN];
    char clean_phone[MAX_PHONE_LEN];
    char clean_addr[MAX_ADDRESS_LEN];
    safe_strcpy(clean_name, name, sizeof(clean_name));
    safe_strcpy(clean_phone, phone, sizeof(clean_phone));
    safe_strcpy(clean_addr, address ? address : "", sizeof(clean_addr));
    trim_whitespace(clean_name);
    trim_whitespace(clean_phone);
    trim_whitespace(clean_addr);

    if (clean_name[0] == '\0' || clean_phone[0] == '\0') {
        return NULL;
    }

    Customer *existing = customer_find_by_phone(table, clean_phone);
    if (existing) {
        /* Update name/address if provided and non-empty */
        if (clean_name[0] != '\0') {
            safe_strcpy(existing->name, clean_name, sizeof(existing->name));
        }
        if (clean_addr[0] != '\0') {
            safe_strcpy(existing->address, clean_addr, sizeof(existing->address));
        }
        return existing;
    }

    return customer_insert_loaded(table, table->next_customer_id,
                                  clean_name, clean_phone, clean_addr,
                                  0.0, NULL, 0);
}

bool customer_add_order(Customer *customer, int order_id, double amount) {
    if (!customer || order_id <= 0) return false;

    if (customer->order_count >= customer->order_capacity) {
        size_t new_cap = customer->order_capacity == 0
                             ? INITIAL_CUST_ORDER_CAP
                             : customer->order_capacity * 2;
        int *new_ids = realloc(customer->order_ids, new_cap * sizeof(int));
        if (!new_ids) return false;
        customer->order_ids = new_ids;
        customer->order_capacity = new_cap;
    }

    customer->order_ids[customer->order_count++] = order_id;
    customer->total_spent += amount;
    return true;
}

void customer_adjust_spent(Customer *customer, double delta) {
    if (!customer) return;
    customer->total_spent += delta;
    if (customer->total_spent < 0.0) {
        customer->total_spent = 0.0;
    }
}

int customer_get_completed_or_active_count(const Customer *customer,
                                           const OrderManager *om) {
    if (!customer || !om) return 0;
    int valid_count = 0;
    for (size_t i = 0; i < customer->order_count; i++) {
        const Order *ord = order_find_by_id(om, customer->order_ids[i]);
        if (ord && ord->status != STATUS_CANCELLED) {
            valid_count++;
        }
    }
    return valid_count;
}

void customer_print_all(const CustomerTable *table) {
    printf("\n================================================================================\n");
    printf("  REGISTERED CUSTOMERS (%zu total)\n", table ? table->count : 0);
    printf("================================================================================\n");
    printf("%-6s %-22s %-16s %-10s %-12s\n",
           "ID", "Name", "Phone", "Orders", "Spent ($)");
    printf("--------------------------------------------------------------------------------\n");

    if (!table || table->count == 0) {
        printf("  (No customers registered yet)\n");
    } else {
        for (size_t i = 0; i < CUSTOMER_HASH_BUCKETS; i++) {
            const Customer *curr = table->buckets[i];
            while (curr) {
                printf("%-6d %-22.22s %-16.16s %-10zu %12.2f\n",
                       curr->customer_id,
                       curr->name,
                       curr->phone,
                       curr->order_count,
                       curr->total_spent);
                curr = curr->next;
            }
        }
    }
    printf("================================================================================\n");
}
