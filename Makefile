CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2 -Iinclude
SAN_FLAGS ?= -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g
TSAN_FLAGS ?= -fsanitize=thread -fno-omit-frame-pointer -g
UNAME_S := $(shell uname -s 2>/dev/null || echo Windows)
ifeq ($(filter Windows% MINGW% MSYS%,$(UNAME_S)),)
  LDFLAGS += -pthread
endif

.PHONY: all test test-san test-tsan clean

all: build/test_double_fetch

build:
	mkdir -p build

build/test_double_fetch: src/virtio_ring_audit.c tests/test_double_fetch.c include/virtio_ring_audit.h | build
	$(CC) $(CFLAGS) src/virtio_ring_audit.c tests/test_double_fetch.c $(LDFLAGS) -o $@

test: build/test_double_fetch
	./build/test_double_fetch

test-san: src/virtio_ring_audit.c tests/test_double_fetch.c include/virtio_ring_audit.h | build
	$(CC) $(CFLAGS) $(SAN_FLAGS) src/virtio_ring_audit.c tests/test_double_fetch.c $(LDFLAGS) -o build/test_double_fetch_san
	./build/test_double_fetch_san

test-tsan: src/virtio_ring_audit.c tests/test_double_fetch.c include/virtio_ring_audit.h | build
	$(CC) $(CFLAGS) $(TSAN_FLAGS) src/virtio_ring_audit.c tests/test_double_fetch.c $(LDFLAGS) -o build/test_double_fetch_tsan
	./build/test_double_fetch_tsan

clean:
	rm -rf build
