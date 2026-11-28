#ifndef STORAGE_H
#define STORAGE_H

#include "types.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/* Directory initialization */
bool storage_init_dirs(void);

/* Binary persistence */
bool storage_save_menu(const MenuList *menu, const char *filepath);
bool storage_load_menu(MenuList *menu, const char *filepath);

bool storage_save_customers(const CustomerTable *table, const char *filepath);
bool storage_load_customers(CustomerTable *table, const char *filepath);

bool storage_save_orders(const OrderManager *om, const char *filepath);
bool storage_load_orders(OrderManager *om, const char *filepath);

bool storage_save_all(const MenuList *menu, const CustomerTable *customers,
                      const OrderManager *om);
void storage_load_all(MenuList *menu, CustomerTable *customers,
                      OrderManager *om);

/* Receipt & Report text file generation */
void storage_format_receipt(const Order *order, FILE *out);
bool storage_save_receipt(const Order *order, char *out_path, size_t out_path_size);
bool storage_save_daily_report(const DailySalesReport *report,
                               char *out_path, size_t out_path_size);

#endif /* STORAGE_H */
