# virtio-desc-audit

Minimal C11 two-phase fail-closed reference implementation and double-fetch (`CWE-367`) / cyclic-ring (`-ELOOP`) test suite for paravirtualised VirtIO split-ring descriptor chains, accompanying Kestrel Lab technical note [KSL-2026-01](https://kestrellab.net/research#ksl-2026-01).

## Overview

In VirtIO split-ring queues, `struct vring_desc` tables live in guest-writable shared memory. Host backends that validate `len` / `flags` and subsequently re-read fields from guest RAM expose a time-of-check-to-time-of-use (`CWE-367`) race condition, while single-phase walks can submit partial DMA operations before discovering a malformed or cyclic chain.

`virtio-desc-audit` demonstrates:
- **Two-phase fail-closed chain validation:** Phase 1 snapshots each descriptor once into a bounded private host stack array (`read_once_u64/u32/u16` + `atomic_thread_fence(memory_order_acquire)`) and validates all indices, lengths, and chain termination before Phase 2 invokes `submit_cb`. Invalid, out-of-bounds, oversized, or cyclic (`-ELOOP`) chains produce **zero** DMA submissions.
- **Explicit concurrency scope:** Volatile per-field reads prevent compiler/host double-fetch TOCTOU against validated values; they do not provide a hardware-atomic multi-word burst across concurrent torn guest writes.
- **Verification suite (`tests/test_double_fetch.c`):** Unit tests verifying valid chains and zero-submission rejection on zero-length, oversize, out-of-bounds, and cyclic chains, a callback-interleaved shared-memory mutation test, and a 50,000-iteration POSIX `pthread` racing-guest stress test on Linux/macOS.

## Build & Test

```bash
make test
```

On Linux/macOS with Clang/GCC sanitisers (`-fsanitize=address,undefined -fno-sanitize-recover=all`):
```bash
make test-san
```

## Security & Disclosure

Report security issues in accordance with [SECURITY.md](SECURITY.md) or via `security@kestrellab.net` (OpenPGP fingerprint `D55E B86E 6B62 FF84 E148 A2DA 9388 B561 B23F 7B7E`).

## Licence

Apache License 2.0 – see [LICENSE](LICENSE).
