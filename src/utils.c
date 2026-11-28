#include "utils.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <errno.h>
#else
#include <errno.h>
#include <sys/stat.h>
#endif

void safe_strcpy(char *dest, const char *src, size_t dest_size) {
    if (!dest || dest_size == 0) {
        return;
    }
    if (!src) {
        dest[0] = '\0';
        return;
    }
    size_t i = 0;
    while (i + 1 < dest_size && src[i] != '\0') {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
}

void trim_whitespace(char *str) {
    if (!str) {
        return;
    }
    size_t len = strlen(str);
    size_t start = 0;
    while (start < len && isspace((unsigned char)str[start])) {
        start++;
    }
    size_t end = len;
    while (end > start && isspace((unsigned char)str[end - 1])) {
        end--;
    }
    if (start > 0) {
        memmove(str, str + start, end - start);
    }
    str[end - start] = '\0';
}

int ci_strcmp(const char *a, const char *b) {
    if (!a && !b) return 0;
    if (!a) return -1;
    if (!b) return 1;

    while (*a && *b) {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) {
            return ca - cb;
        }
        a++;
        b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

bool ci_contains(const char *haystack, const char *needle) {
    if (!haystack || !needle) {
        return false;
    }
    if (needle[0] == '\0') {
        return true;
    }
    size_t n_len = strlen(needle);
    size_t h_len = strlen(haystack);
    if (n_len > h_len) {
        return false;
    }
    for (size_t i = 0; i <= h_len - n_len; i++) {
        size_t j = 0;
        while (j < n_len &&
               tolower((unsigned char)haystack[i + j]) ==
               tolower((unsigned char)needle[j])) {
            j++;
        }
        if (j == n_len) {
            return true;
        }
    }
    return false;
}

void get_current_datetime(char *timestamp_buf, size_t ts_size,
                          char *date_buf, size_t date_size) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    if (tm_info) {
        if (timestamp_buf && ts_size > 0) {
            strftime(timestamp_buf, ts_size, "%Y-%m-%d %H:%M:%S", tm_info);
        }
        if (date_buf && date_size > 0) {
            strftime(date_buf, date_size, "%Y-%m-%d", tm_info);
        }
    } else {
        safe_strcpy(timestamp_buf, "1970-01-01 00:00:00", ts_size);
        safe_strcpy(date_buf, "1970-01-01", date_size);
    }
}

const char *order_status_to_str(OrderStatus status) {
    switch (status) {
        case STATUS_PENDING:   return "PENDING";
        case STATUS_PREPARING: return "PREPARING";
        case STATUS_READY:     return "READY";
        case STATUS_COMPLETED: return "COMPLETED";
        case STATUS_CANCELLED: return "CANCELLED";
        default:               return "UNKNOWN";
    }
}

const char *policy_to_str(ProcessingPolicy policy) {
    switch (policy) {
        case POLICY_FIFO:     return "FIFO (First-In, First-Out Queue)";
        case POLICY_PRIORITY: return "PRIORITY (Express-First Binary Heap)";
        default:              return "UNKNOWN";
    }
}

const char *order_type_to_str(OrderType type) {
    switch (type) {
        case ORDER_TYPE_DINE_IN:  return "Dine-In";
        case ORDER_TYPE_TAKEAWAY: return "Takeaway";
        case ORDER_TYPE_DELIVERY: return "Delivery";
        default:                  return "Unknown";
    }
}

const char *priority_to_str(OrderPriority priority) {
    switch (priority) {
        case PRIORITY_EXPRESS:  return "EXPRESS";
        case PRIORITY_STANDARD: return "STANDARD";
        default:                return "UNKNOWN";
    }
}

bool ensure_directory_exists(const char *path) {
    if (!path || path[0] == '\0') {
        return false;
    }
#ifdef _WIN32
    if (_mkdir(path) == 0 || errno == EEXIST) {
        return true;
    }
#else
    if (mkdir(path, 0755) == 0 || errno == EEXIST) {
        return true;
    }
#endif
    return false;
}
