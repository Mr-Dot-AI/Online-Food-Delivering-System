CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -pedantic -Iinclude

CORE_SRCS = src/utils.c src/menu.c src/customer.c src/order.c src/storage.c
APP_SRCS  = $(CORE_SRCS) src/ui.c src/main.c
TEST_SRCS = $(CORE_SRCS) tests/test_system.c

all: food_ordering.exe test_system.exe

food_ordering.exe: $(APP_SRCS)
	$(CC) $(CFLAGS) $(APP_SRCS) -o food_ordering.exe

test_system.exe: $(TEST_SRCS)
	$(CC) $(CFLAGS) $(TEST_SRCS) -o test_system.exe

test: test_system.exe
	./test_system.exe

clean:
	rm -f food_ordering.exe test_system.exe
