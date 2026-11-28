#include "menu.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INITIAL_MENU_CAPACITY 16

void menu_init(MenuList *menu) {
    if (!menu) return;
    menu->items = NULL;
    menu->count = 0;
    menu->capacity = 0;
    menu->next_item_id = 101;
}

void menu_free(MenuList *menu) {
    if (!menu) return;
    free(menu->items);
    menu->items = NULL;
    menu->count = 0;
    menu->capacity = 0;
    menu->next_item_id = 101;
}

static bool menu_ensure_capacity(MenuList *menu, size_t needed) {
    if (needed <= menu->capacity) {
        return true;
    }
    size_t new_cap = menu->capacity == 0 ? INITIAL_MENU_CAPACITY : menu->capacity * 2;
    while (new_cap < needed) {
        new_cap *= 2;
    }
    MenuItem *new_items = realloc(menu->items, new_cap * sizeof(MenuItem));
    if (!new_items) {
        return false;
    }
    menu->items = new_items;
    menu->capacity = new_cap;
    return true;
}

int menu_add_item(MenuList *menu, const char *name, const char *category,
                  double price, bool available) {
    if (!menu || !name || !category || price <= 0.0) {
        return -1;
    }

    char clean_name[MAX_NAME_LEN];
    char clean_cat[MAX_CATEGORY_LEN];
    safe_strcpy(clean_name, name, sizeof(clean_name));
    safe_strcpy(clean_cat, category, sizeof(clean_cat));
    trim_whitespace(clean_name);
    trim_whitespace(clean_cat);

    if (clean_name[0] == '\0' || clean_cat[0] == '\0') {
        return -1;
    }

    if (!menu_ensure_capacity(menu, menu->count + 1)) {
        return -1;
    }

    MenuItem item;
    memset(&item, 0, sizeof(item));
    item.id = menu->next_item_id++;
    safe_strcpy(item.name, clean_name, sizeof(item.name));
    safe_strcpy(item.category, clean_cat, sizeof(item.category));
    item.price = price;
    item.available = available;

    menu->items[menu->count++] = item;
    return item.id;
}

static int compare_menu_items(const MenuItem *a, const MenuItem *b, MenuSortMode mode) {
    switch (mode) {
        case SORT_BY_ID_ASC:
            return (a->id < b->id) ? -1 : (a->id > b->id ? 1 : 0);
        case SORT_BY_PRICE_ASC:
            if (a->price < b->price) return -1;
            if (a->price > b->price) return 1;
            return (a->id < b->id) ? -1 : (a->id > b->id ? 1 : 0);
        case SORT_BY_PRICE_DESC:
            if (a->price > b->price) return -1;
            if (a->price < b->price) return 1;
            return (a->id < b->id) ? -1 : (a->id > b->id ? 1 : 0);
        default:
            return 0;
    }
}

static void merge_ranges(MenuItem *arr, MenuItem *tmp, size_t left, size_t mid,
                         size_t right, MenuSortMode mode) {
    size_t i = left;
    size_t j = mid + 1;
    size_t k = left;

    while (i <= mid && j <= right) {
        if (compare_menu_items(&arr[i], &arr[j], mode) <= 0) {
            tmp[k++] = arr[i++];
        } else {
            tmp[k++] = arr[j++];
        }
    }
    while (i <= mid) {
        tmp[k++] = arr[i++];
    }
    while (j <= right) {
        tmp[k++] = arr[j++];
    }
    for (size_t idx = left; idx <= right; idx++) {
        arr[idx] = tmp[idx];
    }
}

static void merge_sort_rec(MenuItem *arr, MenuItem *tmp, size_t left, size_t right,
                           MenuSortMode mode) {
    if (left >= right) {
        return;
    }
    size_t mid = left + (right - left) / 2;
    merge_sort_rec(arr, tmp, left, mid, mode);
    merge_sort_rec(arr, tmp, mid + 1, right, mode);
    merge_ranges(arr, tmp, left, mid, right, mode);
}

void menu_sort(MenuList *menu, MenuSortMode mode) {
    if (!menu || menu->count < 2) {
        return;
    }
    MenuItem *tmp = malloc(menu->count * sizeof(MenuItem));
    if (!tmp) {
        return;
    }
    merge_sort_rec(menu->items, tmp, 0, menu->count - 1, mode);
    free(tmp);
}

static bool is_sorted_by_id(const MenuList *menu) {
    for (size_t i = 1; i < menu->count; i++) {
        if (menu->items[i - 1].id > menu->items[i].id) {
            return false;
        }
    }
    return true;
}

/* Uses Binary Search (sorting by ID first if needed) */
MenuItem *menu_find_by_id(MenuList *menu, int item_id) {
    if (!menu || menu->count == 0) {
        return NULL;
    }
    if (!is_sorted_by_id(menu)) {
        menu_sort(menu, SORT_BY_ID_ASC);
    }

    size_t low = 0;
    size_t high = menu->count - 1;
    while (low <= high) {
        size_t mid = low + (high - low) / 2;
        if (menu->items[mid].id == item_id) {
            return &menu->items[mid];
        } else if (menu->items[mid].id < item_id) {
            low = mid + 1;
        } else {
            if (mid == 0) {
                break;
            }
            high = mid - 1;
        }
    }
    return NULL;
}

bool menu_update_price(MenuList *menu, int item_id, double new_price) {
    if (!menu || new_price <= 0.0) {
        return false;
    }
    MenuItem *item = menu_find_by_id(menu, item_id);
    if (!item) {
        return false;
    }
    item->price = new_price;
    return true;
}

bool menu_set_availability(MenuList *menu, int item_id, bool available) {
    if (!menu) {
        return false;
    }
    MenuItem *item = menu_find_by_id(menu, item_id);
    if (!item) {
        return false;
    }
    item->available = available;
    return true;
}

bool menu_remove_item_if_unavailable(MenuList *menu, int item_id) {
    if (!menu || menu->count == 0) {
        return false;
    }
    for (size_t i = 0; i < menu->count; i++) {
        if (menu->items[i].id == item_id) {
            if (menu->items[i].available) {
                return false; /* Only unavailable items may be removed */
            }
            for (size_t j = i; j + 1 < menu->count; j++) {
                menu->items[j] = menu->items[j + 1];
            }
            menu->count--;
            return true;
        }
    }
    return false;
}

int menu_remove_all_unavailable(MenuList *menu) {
    if (!menu || menu->count == 0) {
        return 0;
    }
    size_t write_idx = 0;
    int removed = 0;
    for (size_t i = 0; i < menu->count; i++) {
        if (menu->items[i].available) {
            menu->items[write_idx++] = menu->items[i];
        } else {
            removed++;
        }
    }
    menu->count = write_idx;
    return removed;
}

size_t menu_search_by_name(const MenuList *menu, const char *query,
                           MenuItem *results, size_t max_results, bool only_available) {
    if (!menu || !query || !results || max_results == 0) {
        return 0;
    }
    char clean_query[MAX_NAME_LEN];
    safe_strcpy(clean_query, query, sizeof(clean_query));
    trim_whitespace(clean_query);

    size_t found = 0;
    for (size_t i = 0; i < menu->count && found < max_results; i++) {
        if (only_available && !menu->items[i].available) {
            continue;
        }
        if (ci_contains(menu->items[i].name, clean_query)) {
            results[found++] = menu->items[i];
        }
    }
    return found;
}

size_t menu_search_by_category(const MenuList *menu, const char *category,
                               MenuItem *results, size_t max_results, bool only_available) {
    if (!menu || !category || !results || max_results == 0) {
        return 0;
    }
    char clean_cat[MAX_CATEGORY_LEN];
    safe_strcpy(clean_cat, category, sizeof(clean_cat));
    trim_whitespace(clean_cat);

    size_t found = 0;
    for (size_t i = 0; i < menu->count && found < max_results; i++) {
        if (only_available && !menu->items[i].available) {
            continue;
        }
        if (ci_contains(menu->items[i].category, clean_cat)) {
            results[found++] = menu->items[i];
        }
    }
    return found;
}

void menu_print_items(const MenuItem *items, size_t count, const char *title) {
    printf("\n================================================================================\n");
    printf("  %s\n", title ? title : "FOOD MENU");
    printf("================================================================================\n");
    printf("%-8s %-28s %-16s %10s   %-12s\n",
           "Item ID", "Food Name", "Category", "Price ($)", "Status");
    printf("--------------------------------------------------------------------------------\n");

    if (!items || count == 0) {
        printf("  (No items to display)\n");
    } else {
        for (size_t i = 0; i < count; i++) {
            printf("%-8d %-28.28s %-16.16s %10.2f   %-12s\n",
                   items[i].id,
                   items[i].name,
                   items[i].category,
                   items[i].price,
                   items[i].available ? "Available" : "Unavailable");
        }
    }
    printf("================================================================================\n");
}

void menu_print(const MenuList *menu, bool only_available) {
    if (!menu) return;
    if (!only_available) {
        menu_print_items(menu->items, menu->count, "COMPLETE RESTAURANT MENU");
        return;
    }

    MenuItem *avail = malloc((menu->count > 0 ? menu->count : 1) * sizeof(MenuItem));
    if (!avail) return;
    size_t count = 0;
    for (size_t i = 0; i < menu->count; i++) {
        if (menu->items[i].available) {
            avail[count++] = menu->items[i];
        }
    }
    menu_print_items(avail, count, "AVAILABLE FOOD MENU");
    free(avail);
}

void menu_seed_defaults(MenuList *menu) {
    if (!menu || menu->count > 0) return;

    menu_add_item(menu, "Crispy Garlic Bread",    "Starters",   5.50, true);
    menu_add_item(menu, "Tomato Basil Soup",      "Starters",   6.25, true);
    menu_add_item(menu, "Paneer Tikka Platter",   "Starters",   9.50, true);
    menu_add_item(menu, "Margherita Pizza",       "Pizza",     12.99, true);
    menu_add_item(menu, "Pepperoni Feast Pizza",  "Pizza",     15.49, true);
    menu_add_item(menu, "Classic Chicken Burger", "Burgers",   10.75, true);
    menu_add_item(menu, "Veggie Deluxe Burger",   "Burgers",    9.25, true);
    menu_add_item(menu, "Alfredo Penne Pasta",    "Mains",     13.50, true);
    menu_add_item(menu, "Grilled Salmon Bowl",    "Mains",     18.99, true);
    menu_add_item(menu, "Hyderabadi Veg Biryani", "Mains",     14.25, true);
    menu_add_item(menu, "Iced Lemon Tea",         "Beverages",  3.50, true);
    menu_add_item(menu, "Cold Brew Coffee",       "Beverages",  4.50, true);
    menu_add_item(menu, "Chocolate Lava Cake",    "Desserts",   6.99, true);
    menu_add_item(menu, "Seasonal Mango Sorbet",  "Desserts",   5.75, false);
}
