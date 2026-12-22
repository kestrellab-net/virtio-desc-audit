#ifndef KSL_VIRTIO_RING_AUDIT_H
#define KSL_VIRTIO_RING_AUDIT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VRING_DESC_F_NEXT 1u
#define KSL_MAX_IO_BYTES (64u * 1024u)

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
 * Walks a guest-writable VirtIO split-ring descriptor chain starting at `head`.
 * Snapshots each descriptor once into private stack storage with an acquire
 * barrier before validation, eliminating CWE-367 double-fetch races, and fails
 * closed with KSL_ERR_ELOOP on cyclic descriptor chains.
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
