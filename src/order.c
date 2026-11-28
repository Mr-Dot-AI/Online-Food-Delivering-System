#include "order.h"
#include "customer.h"
#include "menu.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INITIAL_ORDER_CAP 16
#define INITIAL_HEAP_CAP  16

/* ---------------- FIFO Queue Helpers ---------------- */

static void queue_init(OrderQueue *q) {
    q->front = NULL;
    q->rear = NULL;
    q->count = 0;
}

static void queue_free(OrderQueue *q) {
    QueueNode *curr = q->front;
    while (curr) {
        QueueNode *next = curr->next;
        free(curr);
        curr = next;
    }
    q->front = NULL;
    q->rear = NULL;
    q->count = 0;
}

static bool queue_enqueue(OrderQueue *q, int order_id) {
    QueueNode *node = malloc(sizeof(QueueNode));
    if (!node) return false;
    node->order_id = order_id;
    node->next = NULL;
    if (q->rear) {
        q->rear->next = node;
    } else {
        q->front = node;
    }
    q->rear = node;
    q->count++;
    return true;
}

static int queue_dequeue(OrderQueue *q) {
    if (!q->front) return -1;
    QueueNode *node = q->front;
    int order_id = node->order_id;
    q->front = node->next;
    if (!q->front) {
        q->rear = NULL;
    }
    free(node);
    q->count--;
    return order_id;
}

static bool queue_remove(OrderQueue *q, int order_id) {
    QueueNode *curr = q->front;
    QueueNode *prev = NULL;
    while (curr) {
        if (curr->order_id == order_id) {
            if (prev) {
                prev->next = curr->next;
            } else {
                q->front = curr->next;
            }
            if (q->rear == curr) {
                q->rear = prev;
            }
            free(curr);
            q->count--;
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

/* ---------------- Binary Heap (Priority Queue) Helpers ---------------- */

static void heap_init(OrderHeap *h) {
    h->data = NULL;
    h->count = 0;
    h->capacity = 0;
}

static void heap_free(OrderHeap *h) {
    free(h->data);
    h->data = NULL;
    h->count = 0;
    h->capacity = 0;
}

/* Higher priority comes first; tie-breaker is smaller arrival_seq (FIFO) */
static bool heap_higher(const HeapEntry *a, const HeapEntry *b) {
    if (a->priority != b->priority) {
        return a->priority > b->priority;
    }
    return a->arrival_seq < b->arrival_seq;
}

static void heap_swap(HeapEntry *a, HeapEntry *b) {
    HeapEntry tmp = *a;
    *a = *b;
    *b = tmp;
}

static void heap_sift_up(OrderHeap *h, size_t idx) {
    while (idx > 0) {
        size_t parent = (idx - 1) / 2;
        if (heap_higher(&h->data[idx], &h->data[parent])) {
            heap_swap(&h->data[idx], &h->data[parent]);
            idx = parent;
        } else {
            break;
        }
    }
}

static void heap_sift_down(OrderHeap *h, size_t idx) {
    while (true) {
        size_t left = 2 * idx + 1;
        size_t right = 2 * idx + 2;
        size_t best = idx;

        if (left < h->count && heap_higher(&h->data[left], &h->data[best])) {
            best = left;
        }
        if (right < h->count && heap_higher(&h->data[right], &h->data[best])) {
            best = right;
        }
        if (best == idx) {
            break;
        }
        heap_swap(&h->data[idx], &h->data[best]);
        idx = best;
    }
}

static bool heap_push(OrderHeap *h, int order_id, OrderPriority priority,
                      unsigned long arrival_seq) {
    if (h->count >= h->capacity) {
        size_t new_cap = h->capacity == 0 ? INITIAL_HEAP_CAP : h->capacity * 2;
        HeapEntry *new_data = realloc(h->data, new_cap * sizeof(HeapEntry));
        if (!new_data) return false;
        h->data = new_data;
        h->capacity = new_cap;
    }
    h->data[h->count].order_id = order_id;
    h->data[h->count].priority = priority;
    h->data[h->count].arrival_seq = arrival_seq;
    heap_sift_up(h, h->count);
    h->count++;
    return true;
}

static int heap_pop(OrderHeap *h) {
    if (h->count == 0) return -1;
    int top_id = h->data[0].order_id;
    h->count--;
    if (h->count > 0) {
        h->data[0] = h->data[h->count];
        heap_sift_down(h, 0);
    }
    return top_id;
}

static bool heap_remove(OrderHeap *h, int order_id) {
    for (size_t i = 0; i < h->count; i++) {
        if (h->data[i].order_id == order_id) {
            h->count--;
            if (i < h->count) {
                h->data[i] = h->data[h->count];
                heap_sift_up(h, i);
                heap_sift_down(h, i);
            }
            return true;
        }
    }
    return false;
}

/* ---------------- Order Manager Lifecycle ---------------- */

void order_manager_init(OrderManager *om) {
    if (!om) return;
    om->orders = NULL;
    om->count = 0;
    om->capacity = 0;
    om->next_order_id = 1001;
    om->next_arrival_seq = 1;
    om->active_policy = POLICY_FIFO;
    queue_init(&om->fifo_queue);
    heap_init(&om->priority_heap);
}

void order_manager_free(OrderManager *om) {
    if (!om) return;
    free(om->orders);
    om->orders = NULL;
    om->count = 0;
    om->capacity = 0;
    om->next_order_id = 1001;
    om->next_arrival_seq = 1;
    queue_free(&om->fifo_queue);
    heap_free(&om->priority_heap);
}

void order_manager_rebuild_queues(OrderManager *om) {
    if (!om) return;
    queue_free(&om->fifo_queue);
    heap_free(&om->priority_heap);

    for (size_t i = 0; i < om->count; i++) {
        if (om->orders[i].status == STATUS_PENDING) {
            queue_enqueue(&om->fifo_queue, om->orders[i].order_id);
            heap_push(&om->priority_heap, om->orders[i].order_id,
                      om->orders[i].priority, om->orders[i].arrival_seq);
        }
    }
}

void order_set_policy(OrderManager *om, ProcessingPolicy policy) {
    if (!om) return;
    om->active_policy = policy;
}

ProcessingPolicy order_get_policy(const OrderManager *om) {
    return om ? om->active_policy : POLICY_FIFO;
}

/* ---------------- Billing & Order Operations ---------------- */

void order_calculate_bill(Order *order, int prior_valid_orders) {
    if (!order) return;

    double subtotal = 0.0;
    for (int i = 0; i < order->item_count; i++) {
        order->items[i].line_total =
            order->items[i].unit_price * (double)order->items[i].quantity;
        subtotal += order->items[i].line_total;
    }
    order->subtotal = subtotal;

    /* Bulk vs Promo discount (best of the two) */
    double base_discount_rate = 0.0;
    if (subtotal >= BULK_THRESHOLD_2) {
        base_discount_rate = BULK_RATE_2;
    } else if (subtotal >= BULK_THRESHOLD_1) {
        base_discount_rate = BULK_RATE_1;
    }

    if (order->promo_code[0] != '\0' &&
        ci_strcmp(order->promo_code, PROMO_CODE_STR) == 0 &&
        PROMO_DISCOUNT_RATE > base_discount_rate) {
        base_discount_rate = PROMO_DISCOUNT_RATE;
    }

    /* Loyalty discount stacks for returning customers */
    double loyalty_rate =
        (prior_valid_orders >= LOYALTY_MIN_ORDERS) ? LOYALTY_DISCOUNT_RATE : 0.0;

    double total_discount_rate = base_discount_rate + loyalty_rate;
    if (total_discount_rate > 0.30) {
        total_discount_rate = 0.30; /* Cap discount at 30% */
    }

    order->discount_amount = subtotal * total_discount_rate;
    double discounted_subtotal = subtotal - order->discount_amount;

    order->tax_amount = discounted_subtotal * TAX_RATE;

    order->packaging_charge =
        (order->order_type == ORDER_TYPE_TAKEAWAY ||
         order->order_type == ORDER_TYPE_DELIVERY)
            ? PACKAGING_FEE
            : 0.0;

    order->delivery_charge =
        (order->order_type == ORDER_TYPE_DELIVERY &&
         subtotal < FREE_DELIVERY_THRESHOLD)
            ? DELIVERY_FEE
            : 0.0;

    order->express_charge =
        (order->priority == PRIORITY_EXPRESS) ? EXPRESS_SURCHARGE : 0.0;

    order->total_amount = discounted_subtotal + order->tax_amount +
                          order->packaging_charge + order->delivery_charge +
                          order->express_charge;
}

static bool order_ensure_capacity(OrderManager *om, size_t needed) {
    if (needed <= om->capacity) {
        return true;
    }
    size_t new_cap = om->capacity == 0 ? INITIAL_ORDER_CAP : om->capacity * 2;
    while (new_cap < needed) {
        new_cap *= 2;
    }
    Order *new_orders = realloc(om->orders, new_cap * sizeof(Order));
    if (!new_orders) return false;
    om->orders = new_orders;
    om->capacity = new_cap;
    return true;
}

int order_place(OrderManager *om, MenuList *menu, Customer *customer,
                const CartSelection *selections, int selection_count,
                OrderType order_type, OrderPriority priority,
                const char *promo_code) {
    if (!om || !menu || !customer || !selections || selection_count <= 0) {
        return -1;
    }

    Order new_order;
    memset(&new_order, 0, sizeof(new_order));

    /* Validate and merge duplicate item IDs */
    for (int i = 0; i < selection_count; i++) {
        if (selections[i].quantity <= 0) {
            return -1;
        }
        MenuItem *menu_item = menu_find_by_id(menu, selections[i].item_id);
        if (!menu_item || !menu_item->available) {
            return -1;
        }

        int existing_idx = -1;
        for (int j = 0; j < new_order.item_count; j++) {
            if (new_order.items[j].item_id == menu_item->id) {
                existing_idx = j;
                break;
            }
        }

        if (existing_idx >= 0) {
            new_order.items[existing_idx].quantity += selections[i].quantity;
        } else {
            if (new_order.item_count >= MAX_ITEMS_PER_ORDER) {
                return -1;
            }
            OrderItem *oi = &new_order.items[new_order.item_count++];
            oi->item_id = menu_item->id;
            safe_strcpy(oi->item_name, menu_item->name, sizeof(oi->item_name));
            oi->unit_price = menu_item->price;
            oi->quantity = selections[i].quantity;
            oi->line_total = oi->unit_price * (double)oi->quantity;
        }
    }

    if (new_order.item_count == 0) {
        return -1;
    }

    if (!order_ensure_capacity(om, om->count + 1)) {
        return -1;
    }

    new_order.order_id = om->next_order_id++;
    new_order.customer_id = customer->customer_id;
    safe_strcpy(new_order.customer_name, customer->name, sizeof(new_order.customer_name));
    safe_strcpy(new_order.customer_phone, customer->phone, sizeof(new_order.customer_phone));
    new_order.order_type = order_type;
    new_order.priority = priority;
    new_order.status = STATUS_PENDING;
    new_order.arrival_seq = om->next_arrival_seq++;

    if (promo_code) {
        safe_strcpy(new_order.promo_code, promo_code, sizeof(new_order.promo_code));
        trim_whitespace(new_order.promo_code);
    }

    get_current_datetime(new_order.created_at, sizeof(new_order.created_at),
                         new_order.date_str, sizeof(new_order.date_str));

    int prior_valid = customer_get_completed_or_active_count(customer, om);
    order_calculate_bill(&new_order, prior_valid);

    om->orders[om->count++] = new_order;

    queue_enqueue(&om->fifo_queue, new_order.order_id);
    heap_push(&om->priority_heap, new_order.order_id,
              new_order.priority, new_order.arrival_seq);

    customer_add_order(customer, new_order.order_id, new_order.total_amount);

    return new_order.order_id;
}

/* Binary search by order_id (orders array is strictly ascending by order_id) */
Order *order_find_by_id(const OrderManager *om, int order_id) {
    if (!om || om->count == 0 || order_id <= 0) {
        return NULL;
    }
    size_t low = 0;
    size_t high = om->count - 1;
    while (low <= high) {
        size_t mid = low + (high - low) / 2;
        if (om->orders[mid].order_id == order_id) {
            return &om->orders[mid];
        } else if (om->orders[mid].order_id < order_id) {
            low = mid + 1;
        } else {
            if (mid == 0) break;
            high = mid - 1;
        }
    }
    return NULL;
}

Order *order_process_next(OrderManager *om) {
    if (!om) return NULL;

    int next_id = -1;
    if (om->active_policy == POLICY_FIFO) {
        while (om->fifo_queue.count > 0) {
            int candidate = queue_dequeue(&om->fifo_queue);
            heap_remove(&om->priority_heap, candidate);
            Order *ord = order_find_by_id(om, candidate);
            if (ord && ord->status == STATUS_PENDING) {
                next_id = candidate;
                break;
            }
        }
    } else {
        while (om->priority_heap.count > 0) {
            int candidate = heap_pop(&om->priority_heap);
            queue_remove(&om->fifo_queue, candidate);
            Order *ord = order_find_by_id(om, candidate);
            if (ord && ord->status == STATUS_PENDING) {
                next_id = candidate;
                break;
            }
        }
    }

    if (next_id < 0) {
        return NULL;
    }

    Order *ord = order_find_by_id(om, next_id);
    if (ord) {
        ord->status = STATUS_PREPARING;
    }
    return ord;
}

bool order_update_status(OrderManager *om, int order_id, OrderStatus new_status) {
    if (!om) return false;
    Order *ord = order_find_by_id(om, order_id);
    if (!ord) return false;

    if (ord->status == STATUS_CANCELLED || ord->status == STATUS_COMPLETED) {
        return false;
    }
    if (new_status == STATUS_CANCELLED) {
        return false; /* Use order_cancel for cancellations */
    }
    if (new_status == STATUS_PENDING && ord->status != STATUS_PENDING) {
        return false; /* Do not revert active orders back to pending */
    }

    if (ord->status == STATUS_PENDING && new_status != STATUS_PENDING) {
        queue_remove(&om->fifo_queue, order_id);
        heap_remove(&om->priority_heap, order_id);
    }

    ord->status = new_status;
    return true;
}

bool order_cancel(OrderManager *om, CustomerTable *customers, int order_id) {
    if (!om) return false;
    Order *ord = order_find_by_id(om, order_id);
    if (!ord) return false;

    /* Only PENDING orders are eligible for cancellation */
    if (ord->status != STATUS_PENDING) {
        return false;
    }

    ord->status = STATUS_CANCELLED;
    queue_remove(&om->fifo_queue, order_id);
    heap_remove(&om->priority_heap, order_id);

    if (customers) {
        Customer *cust = customer_find_by_phone(customers, ord->customer_phone);
        if (cust) {
            customer_adjust_spent(cust, -ord->total_amount);
        }
    }
    return true;
}

/* ---------------- Display & Reporting ---------------- */

void order_print_summary(const Order *order) {
    if (!order) return;
    printf("\n--------------------------------------------------------------------------------\n");
    printf("Order ID: #%d | Date: %s | Status: %s | Policy Tag: %s (%s)\n",
           order->order_id,
           order->created_at,
           order_status_to_str(order->status),
           priority_to_str(order->priority),
           order_type_to_str(order->order_type));
    printf("Customer: %s (ID: %d, Phone: %s)\n",
           order->customer_name, order->customer_id, order->customer_phone);
    printf("Items:\n");
    for (int i = 0; i < order->item_count; i++) {
        printf("  - [ID %d] %-26.26s x%-3d @ $%6.2f = $%7.2f\n",
               order->items[i].item_id,
               order->items[i].item_name,
               order->items[i].quantity,
               order->items[i].unit_price,
               order->items[i].line_total);
    }
    printf("Subtotal: $%.2f | Discount: -$%.2f | Tax: $%.2f | Charges: $%.2f | TOTAL: $%.2f\n",
           order->subtotal,
           order->discount_amount,
           order->tax_amount,
           order->packaging_charge + order->delivery_charge + order->express_charge,
           order->total_amount);
    printf("--------------------------------------------------------------------------------\n");
}

void order_print_all(const OrderManager *om) {
    printf("\n================================================================================\n");
    printf("  ALL ORDERS (%zu total)\n", om ? om->count : 0);
    printf("================================================================================\n");
    printf("%-7s %-18s %-10s %-10s %-10s %10s   %-12s\n",
           "Ord ID", "Customer", "Type", "Priority", "Items", "Total ($)", "Status");
    printf("--------------------------------------------------------------------------------\n");
    if (!om || om->count == 0) {
        printf("  (No orders placed yet)\n");
    } else {
        for (size_t i = 0; i < om->count; i++) {
            const Order *o = &om->orders[i];
            int total_qty = 0;
            for (int j = 0; j < o->item_count; j++) {
                total_qty += o->items[j].quantity;
            }
            printf("%-7d %-18.18s %-10.10s %-10.10s %-10d %10.2f   %-12s\n",
                   o->order_id,
                   o->customer_name,
                   order_type_to_str(o->order_type),
                   priority_to_str(o->priority),
                   total_qty,
                   o->total_amount,
                   order_status_to_str(o->status));
        }
    }
    printf("================================================================================\n");
}

void order_print_pending(const OrderManager *om) {
    if (!om) return;
    printf("\n================================================================================\n");
    printf("  PENDING ORDERS (Active Policy: %s)\n", policy_to_str(om->active_policy));
    printf("================================================================================\n");
    printf("%-5s %-7s %-18s %-10s %-10s %10s   %-19s\n",
           "Pos", "Ord ID", "Customer", "Type", "Priority", "Total ($)", "Placed At");
    printf("--------------------------------------------------------------------------------\n");

    int shown = 0;
    if (om->active_policy == POLICY_FIFO) {
        const QueueNode *curr = om->fifo_queue.front;
        while (curr) {
            const Order *o = order_find_by_id(om, curr->order_id);
            if (o && o->status == STATUS_PENDING) {
                shown++;
                printf("%-5d %-7d %-18.18s %-10.10s %-10.10s %10.2f   %-19s\n",
                       shown, o->order_id, o->customer_name,
                       order_type_to_str(o->order_type),
                       priority_to_str(o->priority),
                       o->total_amount, o->created_at);
            }
            curr = curr->next;
        }
    } else {
        /* Copy heap to display non-destructively in exact priority order */
        OrderHeap temp;
        heap_init(&temp);
        if (om->priority_heap.count > 0) {
            temp.data = malloc(om->priority_heap.count * sizeof(HeapEntry));
            if (temp.data) {
                memcpy(temp.data, om->priority_heap.data,
                       om->priority_heap.count * sizeof(HeapEntry));
                temp.count = om->priority_heap.count;
                temp.capacity = om->priority_heap.count;

                while (temp.count > 0) {
                    int id = heap_pop(&temp);
                    const Order *o = order_find_by_id(om, id);
                    if (o && o->status == STATUS_PENDING) {
                        shown++;
                        printf("%-5d %-7d %-18.18s %-10.10s %-10.10s %10.2f   %-19s\n",
                               shown, o->order_id, o->customer_name,
                               order_type_to_str(o->order_type),
                               priority_to_str(o->priority),
                               o->total_amount, o->created_at);
                    }
                }
            }
        }
        heap_free(&temp);
    }

    if (shown == 0) {
        printf("  (No pending orders in queue)\n");
    }
    printf("================================================================================\n");
}

void order_print_active(const OrderManager *om) {
    printf("\n================================================================================\n");
    printf("  IN-PROGRESS ORDERS (PREPARING / READY)\n");
    printf("================================================================================\n");
    printf("%-7s %-18s %-10s %-10s %10s   %-12s\n",
           "Ord ID", "Customer", "Type", "Priority", "Total ($)", "Status");
    printf("--------------------------------------------------------------------------------\n");
    int count = 0;
    if (om) {
        for (size_t i = 0; i < om->count; i++) {
            const Order *o = &om->orders[i];
            if (o->status == STATUS_PREPARING || o->status == STATUS_READY) {
                count++;
                printf("%-7d %-18.18s %-10.10s %-10.10s %10.2f   %-12s\n",
                       o->order_id, o->customer_name,
                       order_type_to_str(o->order_type),
                       priority_to_str(o->priority),
                       o->total_amount,
                       order_status_to_str(o->status));
            }
        }
    }
    if (count == 0) {
        printf("  (No orders currently preparing or ready)\n");
    }
    printf("================================================================================\n");
}

void order_print_customer_history(const OrderManager *om, const Customer *customer) {
    if (!om || !customer) return;
    printf("\n================================================================================\n");
    printf("  CUSTOMER ORDER HISTORY\n");
    printf("  Customer ID: %d | Name: %s | Phone: %s\n",
           customer->customer_id, customer->name, customer->phone);
    if (customer->address[0] != '\0') {
        printf("  Address: %s\n", customer->address);
    }
    printf("  Total Orders: %zu | Net Total Spent: $%.2f\n",
           customer->order_count, customer->total_spent);
    printf("================================================================================\n");

    if (customer->order_count == 0) {
        printf("  (No orders placed by this customer)\n");
        printf("================================================================================\n");
        return;
    }

    for (size_t i = 0; i < customer->order_count; i++) {
        const Order *ord = order_find_by_id(om, customer->order_ids[i]);
        if (ord) {
            order_print_summary(ord);
        }
    }
}

void order_compute_daily_report(const OrderManager *om, const char *date_str,
                                DailySalesReport *report) {
    if (!report) return;
    memset(report, 0, sizeof(*report));

    if (date_str && date_str[0] != '\0') {
        safe_strcpy(report->date_str, date_str, sizeof(report->date_str));
    } else {
        char ts[MAX_TIMESTAMP_LEN];
        get_current_datetime(ts, sizeof(ts), report->date_str, sizeof(report->date_str));
    }

    if (!om) return;

    bool all_dates = (ci_strcmp(report->date_str, "ALL") == 0);
    for (size_t i = 0; i < om->count; i++) {
        const Order *o = &om->orders[i];
        if (!all_dates && strcmp(o->date_str, report->date_str) != 0) {
            continue;
        }
        report->total_orders++;
        switch (o->status) {
            case STATUS_PENDING:   report->pending_orders++; break;
            case STATUS_PREPARING: report->preparing_orders++; break;
            case STATUS_READY:     report->ready_orders++; break;
            case STATUS_COMPLETED: report->completed_orders++; break;
            case STATUS_CANCELLED: report->cancelled_orders++; break;
        }
        if (o->status != STATUS_CANCELLED) {
            report->gross_subtotal += o->subtotal;
            report->total_discounts += o->discount_amount;
            report->total_taxes += o->tax_amount;
            report->total_charges +=
                (o->packaging_charge + o->delivery_charge + o->express_charge);
            report->total_revenue += o->total_amount;
        }
    }
}

void order_print_daily_report(const DailySalesReport *report) {
    if (!report) return;
    printf("\n================================================================================\n");
    printf("  DAILY SALES REPORT (Date: %s)\n", report->date_str);
    printf("================================================================================\n");
    printf("  Total Orders Placed  : %d\n", report->total_orders);
    printf("    - Completed        : %d\n", report->completed_orders);
    printf("    - Ready            : %d\n", report->ready_orders);
    printf("    - Preparing        : %d\n", report->preparing_orders);
    printf("    - Pending          : %d\n", report->pending_orders);
    printf("    - Cancelled        : %d\n", report->cancelled_orders);
    printf("--------------------------------------------------------------------------------\n");
    printf("  Active/Completed Orders Revenue Breakdown (Excludes Cancelled):\n");
    printf("    Gross Item Subtotal: $%10.2f\n", report->gross_subtotal);
    printf("    Total Discounts    :-$%10.2f\n", report->total_discounts);
    printf("    Total Taxes (GST)  : $%10.2f\n", report->total_taxes);
    printf("    Extra Charges      : $%10.2f\n", report->total_charges);
    printf("    NET REVENUE        : $%10.2f\n", report->total_revenue);
    printf("================================================================================\n");
}
