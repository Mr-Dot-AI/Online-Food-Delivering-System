#ifndef UTILS_H
#define UTILS_H

#include "types.h"
#include <stdbool.h>
#include <stddef.h>

/* Portable string helpers */
void safe_strcpy(char *dest, const char *src, size_t dest_size);
void trim_whitespace(char *str);
int ci_strcmp(const char *a, const char *b);
bool ci_contains(const char *haystack, const char *needle);

/* Date and timestamp formatting */
void get_current_datetime(char *timestamp_buf, size_t ts_size,
                          char *date_buf, size_t date_size);

/* Enum display helpers */
const char *order_status_to_str(OrderStatus status);
const char *policy_to_str(ProcessingPolicy policy);
const char *order_type_to_str(OrderType type);
const char *priority_to_str(OrderPriority priority);

/* Directory creation helper */
bool ensure_directory_exists(const char *path);

#endif /* UTILS_H */
