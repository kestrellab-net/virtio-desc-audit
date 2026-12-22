# virtio-desc-audit

Minimal C11 reference implementation and double-fetch (`CWE-367`) / cyclic-ring (`-ELOOP`) test harness for paravirtualised VirtIO split-ring descriptor chains, accompanying Kestrel Lab technical note [KSL-2026-01](https://kestrellab.net/research#ksl-2026-01).

## Overview

In VirtIO split-ring queues, `struct vring_desc` tables live in guest-writable shared memory. Host backends that validate `len` / `flags` and subsequently re-read fields from guest RAM expose a classic time-of-check-to-time-of-use (`CWE-367`) race condition, while naive loop exits on `steps == qsize` silently treat cyclic descriptor chains as valid.

`virtio-desc-audit` demonstrates:
- Copy-once local stack snapshotting (`read_once_u64/u32/u16`) with an acquire memory fence (`atomic_thread_fence(memory_order_acquire)`).
- Fail-closed cyclic-chain detection returning `-ELOOP` when `VRING_DESC_F_NEXT` remains set after `qsize` steps (mirroring upstream Linux `drivers/vhost/vhost.c`).
- Deterministic unit tests and callback-interleaved concurrent-guest mutation tests (`tests/test_double_fetch.c`).

## Build & Test

```bash
make test
```

On Linux/macOS with Clang/GCC sanitisers:
```bash
make test-san
```

## Security & Disclosure

Report security issues in accordance with [SECURITY.md](SECURITY.md) or via `security@kestrellab.net` (OpenPGP fingerprint `D55E B86E 6B62 FF84 E148 A2DA 9388 B561 B23F 7B7E`).

## Licence

Apache License 2.0 – see [LICENSE](LICENSE).
