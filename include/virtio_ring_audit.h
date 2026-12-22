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
 * Phase 1 snapshots each descriptor field once from guest-writable shared
 * memory into private host stack storage (`read_once_*` + acquire fence) and
 * validates bounds, length, and acyclicity across the entire chain.
 *
 * Phase 2 invokes `submit_cb` solely from the private host snapshot array only
 * after the full chain passes validation — guaranteeing zero DMA submissions
 * on invalid, oversized, out-of-bounds, or cyclic (`KSL_ERR_ELOOP`) chains and
 * preventing host CWE-367 re-fetches of guest RAM after validation.
 *
 * Note: Individual volatile field loads prevent compiler/host re-fetch TOCTOU
 * against the validated values; they do not provide a hardware-atomic multi-word
 * snapshot across concurrent torn guest writes.
 */
int ksl_process_desc_chain(volatile const struct vring_desc *guest_ring,
                           uint16_t qsize,
                           uint16_t head,
                           ksl_dma_submit_fn submit_cb,
                           void *ctx);

#ifdef __cplusplus
}
#endif

#endif /* KSL_VIRTIO_RING_AUDIT_H */
