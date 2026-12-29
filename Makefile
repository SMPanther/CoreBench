CC = gcc
CPPFLAGS += -D_GNU_SOURCE
CFLAGS = -O2 -std=c11 -Wall -Wextra -pthread
LDLIBS += -pthread
SRC = src/main.c src/animation.c src/sort_display.c src/common.c src/kernels.c src/process.c src/threads.c
OBJ = $(SRC:.c=.o)

.PHONY: all test benchmark clean
all: bench
bench: $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)
$(OBJ): src/bench.h
src/sort_display.o src/animation.o: src/sort_display.h
src/sort_display.o src/animation.o src/kernels.o src/main.o: src/animation.h
sync_demo: tests/sync_demo.c src/common.o
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -Isrc -o $@ $^ $(LDLIBS)
test: bench sync_demo
	python3 tests/test_suite.py
	python3 tests/test_animation.py
benchmark: bench
	python3 tests/benchmark.py
clean:
	$(RM) $(OBJ) bench sync_demo
