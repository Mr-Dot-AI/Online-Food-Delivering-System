#ifndef MENU_H
#define MENU_H

#include "types.h"
#include <stdbool.h>
#include <stddef.h>

typedef enum {
    SORT_BY_ID_ASC = 0,
    SORT_BY_PRICE_ASC = 1,
    SORT_BY_PRICE_DESC = 2
} MenuSortMode;

/* Lifecycle */
void menu_init(MenuList *menu);
void menu_free(MenuList *menu);
void menu_seed_defaults(MenuList *menu);

/* CRUD operations */
int menu_add_item(MenuList *menu, const char *name, const char *category,
                  double price, bool available);
bool menu_update_price(MenuList *menu, int item_id, double new_price);
bool menu_set_availability(MenuList *menu, int item_id, bool available);
bool menu_remove_item_if_unavailable(MenuList *menu, int item_id);
int menu_remove_all_unavailable(MenuList *menu);

/* Lookup and Searching */
MenuItem *menu_find_by_id(MenuList *menu, int item_id); /* Binary search after ID sort */
size_t menu_search_by_name(const MenuList *menu, const char *query,
                           MenuItem *results, size_t max_results, bool only_available);
size_t menu_search_by_category(const MenuList *menu, const char *category,
                               MenuItem *results, size_t max_results, bool only_available);

/* Sorting (Merge Sort) */
void menu_sort(MenuList *menu, MenuSortMode mode);

/* Display */
void menu_print(const MenuList *menu, bool only_available);
void menu_print_items(const MenuItem *items, size_t count, const char *title);

#endif /* MENU_H */
