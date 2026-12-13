CC      ?= cc
AR      ?= ar
CFLAGS  ?= -std=c23 -O2 -g -Wall -Wextra -Wpedantic -Iinclude
BUILD   := build
LIB     := $(BUILD)/libmanifold.a
OBJS    := $(BUILD)/manifoldscm.o $(BUILD)/manifold.o $(BUILD)/plane.o

all: $(LIB) $(BUILD)/manifold-check

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.c include/manifold.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(LIB): $(OBJS)
	$(AR) rcs $@ $(OBJS)

$(BUILD)/manifold-check: tools/manifold-check.c $(LIB) include/manifold.h | $(BUILD)
	$(CC) $(CFLAGS) tools/manifold-check.c $(LIB) -o $@

$(BUILD)/test_manifold: tests/test_manifold.c $(LIB) include/manifold.h | $(BUILD)
	$(CC) $(CFLAGS) -Wno-format-truncation tests/test_manifold.c $(LIB) -o $@

test: $(BUILD)/test_manifold
	./$(BUILD)/test_manifold

clean:
	rm -rf $(BUILD)

.PHONY: all test clean
