CC ?= cc
SOLUTION ?= reference.c
ARCH_FLAGS ?=
CFLAGS := -std=c17 -O3 -Wall -Wextra -Werror -fno-fast-math $(ARCH_FLAGS)
LDFLAGS := -lm
TARGET := build/harness

.PHONY: all build test bench callgrind-bin clean FORCE

all: build

build: $(TARGET)

$(TARGET): harness.c $(SOLUTION) FORCE
	@mkdir -p build
	$(CC) $(CFLAGS) -g harness.c $(SOLUTION) -o $(TARGET) $(LDFLAGS)

test: $(TARGET)
	./$(TARGET) --mode=verify

bench: $(TARGET)
	./$(TARGET) --mode=bench

callgrind-bin: $(TARGET)
	./$(TARGET) --mode=callgrind

clean:
	rm -rf build
