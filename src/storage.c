#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "storage.h"
#include "customer.h"
#include "menu.h"
#include "order.h"
#include "utils.h"

typedef struct {
    unsigned int magic;
    int version;
    int next_id;
    size_t count;
} MenuFileHeader;

typedef struct {
    unsigned int magic;
    int version;
    int next_customer_id;
    size_t count;
} CustomerFileHeader;

typedef struct {
    int customer_id;
    char name[MAX_NAME_LEN];
    char phone[MAX_PHONE_LEN];
    char address[MAX_ADDRESS_LEN];
    double total_spent;
    size_t order_count;
} CustomerRecordHeader;

typedef struct {
    unsigned int magic;
    int version;
    int next_order_id;
    unsigned long next_arrival_seq;
    ProcessingPolicy active_policy;
    size_t count;
} OrderFileHeader;

bool storage_init_dirs(void) {
    bool ok = ensure_directory_exists(DATA_DIR);
    ok = ensure_directory_exists(RECEIPTS_DIR) && ok;
    ok = ensure_directory_exists(REPORTS_DIR) && ok;
    return ok;
}

bool storage_save_menu(const MenuList *menu, const char *filepath) {
    if (!menu || !filepath) return false;
    storage_init_dirs();

    FILE *fp = fopen(filepath, "wb");
    if (!fp) return false;

    MenuFileHeader hdr;
    hdr.magic = MENU_FILE_MAGIC;
    hdr.version = DATA_FILE_VERSION;
    hdr.next_id = menu->next_item_id;
    hdr.count = menu->count;

    bool ok = (fwrite(&hdr, sizeof(hdr), 1, fp) == 1);
    if (ok && menu->count > 0) {
        ok = (fwrite(menu->items, sizeof(MenuItem), menu->count, fp) == menu->count);
    }
    fclose(fp);
    return ok;
}

bool storage_load_menu(MenuList *menu, const char *filepath) {
    if (!menu || !filepath) return false;

    FILE *fp = fopen(filepath, "rb");
    if (!fp) return false;

    MenuFileHeader hdr;
    if (fread(&hdr, sizeof(hdr), 1, fp) != 1 ||
        hdr.magic != MENU_FILE_MAGIC ||
        hdr.version != DATA_FILE_VERSION) {
        fclose(fp);
        return false;
    }

    menu_free(menu);
    menu_init(menu);
    menu->next_item_id = hdr.next_id;

    if (hdr.count > 0) {
        menu->items = malloc(hdr.count * sizeof(MenuItem));
        if (!menu->items) {
            fclose(fp);
            return false;
        }
        if (fread(menu->items, sizeof(MenuItem), hdr.count, fp) != hdr.count) {
            menu_free(menu);
            fclose(fp);
            return false;
        }
        menu->count = hdr.count;
        menu->capacity = hdr.count;
    }

    fclose(fp);
    return true;
}

bool storage_save_customers(const CustomerTable *table, const char *filepath) {
    if (!table || !filepath) return false;
    storage_init_dirs();

    FILE *fp = fopen(filepath, "wb");
    if (!fp) return false;

    CustomerFileHeader hdr;
    hdr.magic = CUST_FILE_MAGIC;
    hdr.version = DATA_FILE_VERSION;
    hdr.next_customer_id = table->next_customer_id;
    hdr.count = table->count;

    bool ok = (fwrite(&hdr, sizeof(hdr), 1, fp) == 1);
    if (ok) {
        for (size_t i = 0; i < CUSTOMER_HASH_BUCKETS && ok; i++) {
            const Customer *curr = table->buckets[i];
            while (curr && ok) {
                CustomerRecordHeader rec;
                memset(&rec, 0, sizeof(rec));
                rec.customer_id = curr->customer_id;
                safe_strcpy(rec.name, curr->name, sizeof(rec.name));
                safe_strcpy(rec.phone, curr->phone, sizeof(rec.phone));
                safe_strcpy(rec.address, curr->address, sizeof(rec.address));
                rec.total_spent = curr->total_spent;
                rec.order_count = curr->order_count;

                if (fwrite(&rec, sizeof(rec), 1, fp) != 1) {
                    ok = false;
                    break;
                }
                if (rec.order_count > 0) {
                    if (fwrite(curr->order_ids, sizeof(int), rec.order_count, fp) !=
                        rec.order_count) {
                        ok = false;
                        break;
                    }
                }
                curr = curr->next;
            }
        }
    }

    fclose(fp);
    return ok;
}

bool storage_load_customers(CustomerTable *table, const char *filepath) {
    if (!table || !filepath) return false;

    FILE *fp = fopen(filepath, "rb");
    if (!fp) return false;

    CustomerFileHeader hdr;
    if (fread(&hdr, sizeof(hdr), 1, fp) != 1 ||
        hdr.magic != CUST_FILE_MAGIC ||
        hdr.version != DATA_FILE_VERSION) {
        fclose(fp);
        return false;
    }

    customer_table_free(table);
    customer_table_init(table);
    table->next_customer_id = hdr.next_customer_id;

    for (size_t i = 0; i < hdr.count; i++) {
        CustomerRecordHeader rec;
        if (fread(&rec, sizeof(rec), 1, fp) != 1) {
            customer_table_free(table);
            fclose(fp);
            return false;
        }
        int *ids = NULL;
        if (rec.order_count > 0) {
            ids = malloc(rec.order_count * sizeof(int));
            if (!ids ||
                fread(ids, sizeof(int), rec.order_count, fp) != rec.order_count) {
                free(ids);
                customer_table_free(table);
                fclose(fp);
                return false;
            }
        }
        Customer *inserted = customer_insert_loaded(
            table, rec.customer_id, rec.name, rec.phone, rec.address,
            rec.total_spent, ids, rec.order_count);
        free(ids);
        if (!inserted) {
            customer_table_free(table);
            fclose(fp);
            return false;
        }
    }

    if (hdr.next_customer_id > table->next_customer_id) {
        table->next_customer_id = hdr.next_customer_id;
    }

    fclose(fp);
    return true;
}

bool storage_save_orders(const OrderManager *om, const char *filepath) {
    if (!om || !filepath) return false;
    storage_init_dirs();

    FILE *fp = fopen(filepath, "wb");
    if (!fp) return false;

    OrderFileHeader hdr;
    hdr.magic = ORDR_FILE_MAGIC;
    hdr.version = DATA_FILE_VERSION;
    hdr.next_order_id = om->next_order_id;
    hdr.next_arrival_seq = om->next_arrival_seq;
    hdr.active_policy = om->active_policy;
    hdr.count = om->count;

    bool ok = (fwrite(&hdr, sizeof(hdr), 1, fp) == 1);
    if (ok && om->count > 0) {
        ok = (fwrite(om->orders, sizeof(Order), om->count, fp) == om->count);
    }

    fclose(fp);
    return ok;
}

bool storage_load_orders(OrderManager *om, const char *filepath) {
    if (!om || !filepath) return false;

    FILE *fp = fopen(filepath, "rb");
    if (!fp) return false;

    OrderFileHeader hdr;
    if (fread(&hdr, sizeof(hdr), 1, fp) != 1 ||
        hdr.magic != ORDR_FILE_MAGIC ||
        hdr.version != DATA_FILE_VERSION) {
        fclose(fp);
        return false;
    }

    order_manager_free(om);
    order_manager_init(om);
    om->next_order_id = hdr.next_order_id;
    om->next_arrival_seq = hdr.next_arrival_seq;
    om->active_policy = hdr.active_policy;

    if (hdr.count > 0) {
        om->orders = malloc(hdr.count * sizeof(Order));
        if (!om->orders) {
            fclose(fp);
            return false;
        }
        if (fread(om->orders, sizeof(Order), hdr.count, fp) != hdr.count) {
            order_manager_free(om);
            fclose(fp);
            return false;
        }
        om->count = hdr.count;
        om->capacity = hdr.count;
    }

    order_manager_rebuild_queues(om);
    fclose(fp);
    return true;
}

bool storage_save_all(const MenuList *menu, const CustomerTable *customers,
                      const OrderManager *om) {
    bool ok = true;
    if (menu) ok = storage_save_menu(menu, MENU_DATA_FILE) && ok;
    if (customers) ok = storage_save_customers(customers, CUSTOMER_DATA_FILE) && ok;
    if (om) ok = storage_save_orders(om, ORDER_DATA_FILE) && ok;
    return ok;
}

void storage_load_all(MenuList *menu, CustomerTable *customers,
                      OrderManager *om) {
    storage_init_dirs();
    if (menu) {
        if (!storage_load_menu(menu, MENU_DATA_FILE)) {
            menu_seed_defaults(menu);
            storage_save_menu(menu, MENU_DATA_FILE);
        }
    }
    if (customers) {
        storage_load_customers(customers, CUSTOMER_DATA_FILE);
    }
    if (om) {
        storage_load_orders(om, ORDER_DATA_FILE);
    }
}

void storage_format_receipt(const Order *order, FILE *out) {
    if (!order || !out) return;

    fprintf(out, "\n============================================================\n");
    fprintf(out, "              BISTRO EXPRESS - ORDER RECEIPT\n");
    fprintf(out, "============================================================\n");
    fprintf(out, "Order ID      : #%d\n", order->order_id);
    fprintf(out, "Date & Time   : %s\n", order->created_at);
    fprintf(out, "Customer      : %s (ID: %d)\n",
            order->customer_name, order->customer_id);
    fprintf(out, "Phone         : %s\n", order->customer_phone);
    fprintf(out, "Order Type    : %-12s   Priority: %s\n",
            order_type_to_str(order->order_type),
            priority_to_str(order->priority));
    fprintf(out, "Order Status  : %s\n", order_status_to_str(order->status));
    if (order->promo_code[0] != '\0') {
        fprintf(out, "Promo Code    : %s\n", order->promo_code);
    }
    fprintf(out, "------------------------------------------------------------\n");
    fprintf(out, "%-5s %-25s %5s %9s %10s\n",
            "ID", "Item", "Qty", "Price($)", "Total($)");
    fprintf(out, "------------------------------------------------------------\n");

    for (int i = 0; i < order->item_count; i++) {
        const OrderItem *oi = &order->items[i];
        fprintf(out, "%-5d %-25.25s %5d %9.2f %10.2f\n",
                oi->item_id, oi->item_name, oi->quantity,
                oi->unit_price, oi->line_total);
    }

    fprintf(out, "------------------------------------------------------------\n");
    fprintf(out, "%-42s $%10.2f\n", "Items Subtotal:", order->subtotal);
    if (order->discount_amount > 0.0) {
        fprintf(out, "%-42s-$%10.2f\n",
                "Applicable Discounts (Bulk/Loyalty/Promo):",
                order->discount_amount);
    } else {
        fprintf(out, "%-42s $%10.2f\n", "Applicable Discounts:", 0.0);
    }
    fprintf(out, "%-42s $%10.2f\n", "Tax (5% GST):", order->tax_amount);
    if (order->packaging_charge > 0.0) {
        fprintf(out, "%-42s $%10.2f\n", "Packaging Charge:", order->packaging_charge);
    }
    if (order->delivery_charge > 0.0) {
        fprintf(out, "%-42s $%10.2f\n", "Delivery Charge:", order->delivery_charge);
    } else if (order->order_type == ORDER_TYPE_DELIVERY) {
        fprintf(out, "%-42s $%10.2f\n", "Delivery Charge (Waived >= $40):", 0.0);
    }
    if (order->express_charge > 0.0) {
        fprintf(out, "%-42s $%10.2f\n", "Express Priority Surcharge:", order->express_charge);
    }
    fprintf(out, "============================================================\n");
    fprintf(out, "%-42s $%10.2f\n", "GRAND TOTAL:", order->total_amount);
    fprintf(out, "============================================================\n");
    fprintf(out, "        Thank you for ordering with Bistro Express!\n");
    fprintf(out, "============================================================\n");
}

bool storage_save_receipt(const Order *order, char *out_path, size_t out_path_size) {
    if (!order) return false;
    storage_init_dirs();

    char path[256];
    snprintf(path, sizeof(path), "%s/receipt_%d.txt", RECEIPTS_DIR, order->order_id);

    FILE *fp = fopen(path, "w");
    if (!fp) return false;

    storage_format_receipt(order, fp);
    fclose(fp);

    if (out_path && out_path_size > 0) {
        safe_strcpy(out_path, path, out_path_size);
    }
    return true;
}

bool storage_save_daily_report(const DailySalesReport *report,
                               char *out_path, size_t out_path_size) {
    if (!report) return false;
    storage_init_dirs();

    char path[256];
    snprintf(path, sizeof(path), "%s/sales_report_%s.txt",
             REPORTS_DIR, report->date_str);

    FILE *fp = fopen(path, "w");
    if (!fp) return false;

    fprintf(fp, "================================================================================\n");
    fprintf(fp, "  BISTRO EXPRESS - DAILY SALES REPORT (Date: %s)\n", report->date_str);
    fprintf(fp, "================================================================================\n");
    fprintf(fp, "  Total Orders Placed  : %d\n", report->total_orders);
    fprintf(fp, "    - Completed        : %d\n", report->completed_orders);
    fprintf(fp, "    - Ready            : %d\n", report->ready_orders);
    fprintf(fp, "    - Preparing        : %d\n", report->preparing_orders);
    fprintf(fp, "    - Pending          : %d\n", report->pending_orders);
    fprintf(fp, "    - Cancelled        : %d\n", report->cancelled_orders);
    fprintf(fp, "--------------------------------------------------------------------------------\n");
    fprintf(fp, "  Revenue Breakdown (Excludes Cancelled Orders):\n");
    fprintf(fp, "    Gross Item Subtotal: $%10.2f\n", report->gross_subtotal);
    fprintf(fp, "    Total Discounts    :-$%10.2f\n", report->total_discounts);
    fprintf(fp, "    Total Taxes (GST)  : $%10.2f\n", report->total_taxes);
    fprintf(fp, "    Extra Charges      : $%10.2f\n", report->total_charges);
    fprintf(fp, "    NET REVENUE        : $%10.2f\n", report->total_revenue);
    fprintf(fp, "================================================================================\n");

    fclose(fp);

    if (out_path && out_path_size > 0) {
        safe_strcpy(out_path, path, out_path_size);
    }
    return true;
}
