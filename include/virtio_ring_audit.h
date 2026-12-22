#ifndef KSL_VIRTIO_RING_AUDIT_H
#define KSL_VIRTIO_RING_AUDIT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VRING_DESC_F_NEXT   1u
#define KSL_MAX_IO_BYTES    (64u * 1024u)
#define KSL_MAX_CHAIN_DESCS 256u

#define KSL_ERR_EINVAL (-22)
#define KSL_ERR_E2BIG  (-7)
#define KSL_ERR_ELOOP  (-40)

struct vring_desc {
  uint64_t addr;
  uint32_t len;
  uint16_t flags;
  uint16_t next;
};

typedef void (*ksl_dma_submit_fn)(uint64_t addr, uint32_t len, uint16_t flags, void *ctx);

/*
 * Two-phase fail-closed VirtIO split-ring descriptor chain validator:
 *
 * Phase 1 snapshots each descriptor field once from guest-shared memory using
 * relaxed atomic loads (`__atomic_load_n(..., __ATOMIC_RELAXED)`) followed by
 * a C11 `atomic_thread_fence(memory_order_acquire)` into private host stack
 * storage, validating indices, length bounds, and chain termination across the
 * full bounded chain.
 *
 * Phase 2 invokes `submit_cb` solely from the private host snapshot array only
 * after the entire chain passes validation — guaranteeing zero DMA submissions
 * on zero-length, oversized, out-of-bounds, or cyclic (`KSL_ERR_ELOOP`) chains
 * and preventing host CWE-367 double-fetches of guest RAM after validation.
 *
 * Note: Per-field relaxed atomic loads are C11 data-race-free against matching
 * atomic writers and prevent host TOCTOU reloads against validated values; they
 * do not provide a single multi-word hardware-atomic snapshot across torn
 * multi-field guest writes.
 */
int ksl_process_desc_chain(const struct vring_desc *guest_ring,
                           uint16_t qsize,
                           uint16_t head,
                           ksl_dma_submit_fn submit_cb,
                           void *ctx);

#ifdef __cplusplus
}
#endif

#endif /* KSL_VIRTIO_RING_AUDIT_H */
