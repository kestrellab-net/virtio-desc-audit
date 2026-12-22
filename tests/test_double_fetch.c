#include "virtio_ring_audit.h"

#include <assert.h>
#include <stdio.h>

struct audit_ctx {
  size_t count;
  uint64_t total_bytes;
};

static void mock_submit(uint64_t addr, uint32_t len, uint16_t flags, void *opaque) {
  (void)addr;
  (void)flags;
  struct audit_ctx *c = (struct audit_ctx *)opaque;
  /* Invariant: every submitted DMA length must satisfy bounds check */
  assert(len > 0 && len <= KSL_MAX_IO_BYTES);
  c->count += 1;
  c->total_bytes += len;
}

int main(void) {
  struct audit_ctx ctx = {0, 0};

  /* 1. Valid 3-descriptor chain */
  struct vring_desc ring[4] = {
    {0x1000, 512,  VRING_DESC_F_NEXT, 2},
    {0x2000, 1024, 0,                 0},
    {0x3000, 256,  VRING_DESC_F_NEXT, 1},
    {0x4000, 128,  0,                 0},
  };
  assert(ksl_process_desc_chain(ring, 4, 0, mock_submit, &ctx) == 0);
  assert(ctx.count == 3);
  assert(ctx.total_bytes == 512 + 256 + 1024);

  /* 2. Reject zero-length descriptor */
  struct vring_desc zero_ring[2] = {{0x1000, 0, 0, 0}, {0, 0, 0, 0}};
  assert(ksl_process_desc_chain(zero_ring, 2, 0, mock_submit, &ctx) == KSL_ERR_E2BIG);

  /* 3. Reject oversize descriptor */
  struct vring_desc big_ring[2] = {{0x1000, KSL_MAX_IO_BYTES + 1, 0, 0}, {0, 0, 0, 0}};
  assert(ksl_process_desc_chain(big_ring, 2, 0, mock_submit, &ctx) == KSL_ERR_E2BIG);

  /* 4. Reject out-of-bounds head / next index */
  struct vring_desc oob_ring[2] = {{0x1000, 64, VRING_DESC_F_NEXT, 9}, {0, 0, 0, 0}};
  assert(ksl_process_desc_chain(oob_ring, 2, 0, mock_submit, &ctx) == KSL_ERR_EINVAL);
  assert(ksl_process_desc_chain(oob_ring, 2, 2, mock_submit, &ctx) == KSL_ERR_EINVAL);

  /* 5. Fail closed with -ELOOP on cyclic descriptor chain */
  struct vring_desc loop_ring[2] = {
    {0x1000, 64, VRING_DESC_F_NEXT, 1},
    {0x2000, 64, VRING_DESC_F_NEXT, 0},
  };
  assert(ksl_process_desc_chain(loop_ring, 2, 0, mock_submit, &ctx) == KSL_ERR_ELOOP);

  puts("virtio-desc-audit: all 5 descriptor chain safety tests passed.");
  return 0;
}
