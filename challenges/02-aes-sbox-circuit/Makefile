CC ?= cc
CIRCUIT ?= reference.circuit
CFLAGS := -std=c17 -O3 -Wall -Wextra -Werror
TARGET := build/verifier

.PHONY: all build test bench clean

all: build

build: $(TARGET)

$(TARGET): verifier.c
	@mkdir -p build
	$(CC) $(CFLAGS) verifier.c -o $(TARGET)

test: $(TARGET)
	./$(TARGET) $(CIRCUIT)

bench: $(TARGET)
	./$(TARGET) $(CIRCUIT)

clean:
	rm -rf build
