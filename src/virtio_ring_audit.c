#include "virtio_ring_audit.h"

#include <stdatomic.h>

static inline uint64_t read_once_u64(volatile const uint64_t *p) {
  return *p;
}
static inline uint32_t read_once_u32(volatile const uint32_t *p) {
  return *p;
}
static inline uint16_t read_once_u16(volatile const uint16_t *p) {
  return *p;
}

int ksl_process_desc_chain(volatile const struct vring_desc *guest_ring,
                           uint16_t qsize,
                           uint16_t head,
                           ksl_dma_submit_fn submit_cb,
                           void *ctx) {
  if (!guest_ring || qsize == 0 || qsize > KSL_MAX_CHAIN_DESCS || !submit_cb) {
    return KSL_ERR_EINVAL;
  }

  /* Phase 1: Snapshot and validate the entire descriptor chain into private host stack */
  struct vring_desc staged[KSL_MAX_CHAIN_DESCS];
  uint16_t count = 0;
  uint16_t idx = head;
  int terminated = 0;

  for (uint16_t steps = 0; steps < qsize; ++steps) {
    if (idx >= qsize) {
      return KSL_ERR_EINVAL;
    }

    struct vring_desc local;
    local.addr  = read_once_u64(&guest_ring[idx].addr);
    local.len   = read_once_u32(&guest_ring[idx].len);
    local.flags = read_once_u16(&guest_ring[idx].flags);
    local.next  = read_once_u16(&guest_ring[idx].next);
    atomic_thread_fence(memory_order_acquire);

    if (local.len == 0 || local.len > KSL_MAX_IO_BYTES) {
      return KSL_ERR_E2BIG;
    }

    staged[count++] = local;

    if (!(local.flags & VRING_DESC_F_NEXT)) {
      terminated = 1;
      break;
    }
    idx = local.next;
  }

  if (!terminated) {
    return KSL_ERR_ELOOP;
  }

  /* Phase 2: Commit DMA submissions exclusively from validated host stack snapshots */
  for (uint16_t i = 0; i < count; ++i) {
    submit_cb(staged[i].addr, staged[i].len, staged[i].flags, ctx);
  }
  return 0;
}
