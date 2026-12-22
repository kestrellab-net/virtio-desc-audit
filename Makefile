CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2 -Iinclude
SAN_FLAGS ?= -fsanitize=address,undefined -fno-omit-frame-pointer -g

.PHONY: all test test-san clean

all: build/test_double_fetch

build:
	mkdir -p build

build/test_double_fetch: src/virtio_ring_audit.c tests/test_double_fetch.c include/virtio_ring_audit.h | build
	$(CC) $(CFLAGS) src/virtio_ring_audit.c tests/test_double_fetch.c -o $@

test: build/test_double_fetch
	./build/test_double_fetch

test-san: src/virtio_ring_audit.c tests/test_double_fetch.c include/virtio_ring_audit.h | build
	$(CC) $(CFLAGS) $(SAN_FLAGS) src/virtio_ring_audit.c tests/test_double_fetch.c -o build/test_double_fetch_san
	./build/test_double_fetch_san

clean:
	rm -rf build
