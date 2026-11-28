#ifndef TYPES_H
#define TYPES_H

#include <stddef.h>
#include <stdbool.h>
#include <time.h>

/* String buffer sizes */
#define MAX_NAME_LEN        64
#define MAX_CATEGORY_LEN    32
#define MAX_PHONE_LEN       20
#define MAX_ADDRESS_LEN     128
#define MAX_PROMO_LEN       16
#define MAX_DATE_LEN        20
#define MAX_TIMESTAMP_LEN   24

/* Order item limits */
#define MAX_ITEMS_PER_ORDER 32

/* Hash table size (prime) */
#define CUSTOMER_HASH_BUCKETS 101

/* File paths */
#define DATA_DIR            "data"
#define RECEIPTS_DIR        "data/receipts"
#define REPORTS_DIR         "data/reports"
#define MENU_DATA_FILE      "data/menu.dat"
#define CUSTOMER_DATA_FILE  "data/customers.dat"
#define ORDER_DATA_FILE     "data/orders.dat"

/* File magic headers for validation */
#define MENU_FILE_MAGIC     0x4D454E55U /* "MENU" */
#define CUST_FILE_MAGIC     0x43555354U /* "CUST" */
#define ORDR_FILE_MAGIC     0x4F524452U /* "ORDR" */
#define DATA_FILE_VERSION   1

/* Billing configuration constants */
#define TAX_RATE                0.05    /* 5% GST/Sales tax */
#define BULK_THRESHOLD_1        50.00   /* 10% discount threshold */
#define BULK_RATE_1             0.10
#define BULK_THRESHOLD_2        100.00  /* 15% discount threshold */
#define BULK_RATE_2             0.15
#define LOYALTY_MIN_ORDERS      2       /* >= 2 past non-cancelled orders */
#define LOYALTY_DISCOUNT_RATE   0.05    /* 5% returning customer discount */
#define PROMO_CODE_STR          "SAVE10"
#define PROMO_DISCOUNT_RATE     0.10
#define PACKAGING_FEE           1.00
#define DELIVERY_FEE            4.00
#define FREE_DELIVERY_THRESHOLD 40.00
#define EXPRESS_SURCHARGE       3.00

typedef enum {
    STATUS_PENDING = 0,
    STATUS_PREPARING = 1,
    STATUS_READY = 2,
    STATUS_COMPLETED = 3,
    STATUS_CANCELLED = 4
} OrderStatus;

typedef enum {
    POLICY_FIFO = 0,
    POLICY_PRIORITY = 1
} ProcessingPolicy;

typedef enum {
    ORDER_TYPE_DINE_IN = 0,
    ORDER_TYPE_TAKEAWAY = 1,
    ORDER_TYPE_DELIVERY = 2
} OrderType;

typedef enum {
    PRIORITY_STANDARD = 0,
    PRIORITY_EXPRESS = 1
} OrderPriority;

typedef struct {
    int id;
    char name[MAX_NAME_LEN];
    char category[MAX_CATEGORY_LEN];
    double price;
    bool available;
} MenuItem;

typedef struct {
    MenuItem *items;
    size_t count;
    size_t capacity;
    int next_item_id;
} MenuList;

typedef struct {
    int item_id;
    char item_name[MAX_NAME_LEN];
    double unit_price;
    int quantity;
    double line_total;
} OrderItem;

typedef struct {
    int order_id;
    int customer_id;
    char customer_name[MAX_NAME_LEN];
    char customer_phone[MAX_PHONE_LEN];
    OrderItem items[MAX_ITEMS_PER_ORDER];
    int item_count;

    OrderType order_type;
    OrderPriority priority;
    OrderStatus status;

    double subtotal;
    double discount_amount;
    double tax_amount;
    double packaging_charge;
    double delivery_charge;
    double express_charge;
    double total_amount;

    char promo_code[MAX_PROMO_LEN];
    char created_at[MAX_TIMESTAMP_LEN];
    char date_str[MAX_DATE_LEN]; /* YYYY-MM-DD for daily sales reporting */
    unsigned long arrival_seq;
} Order;

typedef struct CustomerNode {
    int customer_id;
    char name[MAX_NAME_LEN];
    char phone[MAX_PHONE_LEN];
    char address[MAX_ADDRESS_LEN];
    int *order_ids;
    size_t order_count;
    size_t order_capacity;
    double total_spent;
    struct CustomerNode *next;
} Customer;

typedef struct {
    Customer *buckets[CUSTOMER_HASH_BUCKETS];
    size_t count;
    int next_customer_id;
} CustomerTable;

/* Queue node for FIFO processing */
typedef struct QueueNode {
    int order_id;
    struct QueueNode *next;
} QueueNode;

typedef struct {
    QueueNode *front;
    QueueNode *rear;
    size_t count;
} OrderQueue;

/* Binary heap entry for Priority Queue processing */
typedef struct {
    int order_id;
    OrderPriority priority;
    unsigned long arrival_seq;
} HeapEntry;

typedef struct {
    HeapEntry *data;
    size_t count;
    size_t capacity;
} OrderHeap;

typedef struct {
    Order *orders;
    size_t count;
    size_t capacity;
    int next_order_id;
    unsigned long next_arrival_seq;
    ProcessingPolicy active_policy;
    OrderQueue fifo_queue;
    OrderHeap priority_heap;
} OrderManager;

typedef struct {
    char date_str[MAX_DATE_LEN];
    int total_orders;
    int pending_orders;
    int preparing_orders;
    int ready_orders;
    int completed_orders;
    int cancelled_orders;
    double gross_subtotal;
    double total_discounts;
    double total_taxes;
    double total_charges;
    double total_revenue;
} DailySalesReport;

#endif /* TYPES_H */
