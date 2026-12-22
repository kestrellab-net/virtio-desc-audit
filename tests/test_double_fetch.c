#include "virtio_ring_audit.h"

#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>

#if !defined(_WIN32)
#include <pthread.h>
#include <sched.h>
#endif

struct audit_ctx {
  size_t count;
  uint64_t total_bytes;
  struct vring_desc *mutate_target;
  size_t mutate_len;
};

static void mock_submit(uint64_t addr, uint32_t len, uint16_t flags, void *opaque) {
  (void)addr;
  (void)flags;
  struct audit_ctx *c = (struct audit_ctx *)opaque;
  /* Invariant: every submitted DMA length must satisfy bounds check */
  assert(len > 0 && len <= KSL_MAX_IO_BYTES);
  c->count += 1;
  c->total_bytes += len;

  /* If active, simulate a hostile guest mutating shared ring memory mid-commit */
  if (c->mutate_target) {
    for (size_t i = 0; i < c->mutate_len; ++i) {
      __atomic_store_n(&c->mutate_target[i].len, 0xFFFFFFFFu, __ATOMIC_RELAXED);
      __atomic_store_n(&c->mutate_target[i].flags, 0xFFFFu, __ATOMIC_RELAXED);
    }
  }
}

#if !defined(_WIN32)
struct race_args {
  struct vring_desc *ring;
  atomic_int started;
  atomic_int stop;
  atomic_uint_fast64_t mutations;
};

static void *guest_mutator_thread(void *arg) {
  struct race_args *ra = (struct race_args *)arg;
  uint32_t toggle = 0;
  atomic_store_explicit(&ra->started, 1, memory_order_release);
  while (!atomic_load_explicit(&ra->stop, memory_order_acquire)) {
    uint32_t next_len = (toggle++ & 1u) ? 256u : (KSL_MAX_IO_BYTES + 4096u);
    __atomic_store_n(&ra->ring[0].len, next_len, __ATOMIC_RELAXED);
    atomic_fetch_add_explicit(&ra->mutations, 1, memory_order_relaxed);
    if ((toggle & 0x3Fu) == 0u) {
      sched_yield();
    }
  }
  return NULL;
}
#endif

int main(void) {
  /* 1. Valid 3-descriptor chain */
  struct audit_ctx ctx = {0, 0, NULL, 0};
  struct vring_desc ring[4] = {
    {0x1000, 512,  VRING_DESC_F_NEXT, 2},
    {0x2000, 1024, 0,                 0},
    {0x3000, 256,  VRING_DESC_F_NEXT, 1},
    {0x4000, 128,  0,                 0},
  };
  assert(ksl_process_desc_chain(ring, 4, 0, mock_submit, &ctx) == 0);
  assert(ctx.count == 3);
  assert(ctx.total_bytes == 512 + 256 + 1024);

  /* 2. Reject zero-length descriptor with ZERO submissions */
  struct audit_ctx fail_ctx = {0, 0, NULL, 0};
  struct vring_desc zero_ring[2] = {{0x1000, 0, 0, 0}, {0, 0, 0, 0}};
  assert(ksl_process_desc_chain(zero_ring, 2, 0, mock_submit, &fail_ctx) == KSL_ERR_E2BIG);
  assert(fail_ctx.count == 0);

  /* 3. Reject oversize descriptor with ZERO submissions */
  struct vring_desc big_ring[2] = {{0x1000, KSL_MAX_IO_BYTES + 1, 0, 0}, {0, 0, 0, 0}};
  assert(ksl_process_desc_chain(big_ring, 2, 0, mock_submit, &fail_ctx) == KSL_ERR_E2BIG);
  assert(fail_ctx.count == 0);

  /* 4. Reject out-of-bounds head / next index with ZERO partial submissions */
  struct vring_desc oob_ring[2] = {{0x1000, 64, VRING_DESC_F_NEXT, 9}, {0, 0, 0, 0}};
  assert(ksl_process_desc_chain(oob_ring, 2, 0, mock_submit, &fail_ctx) == KSL_ERR_EINVAL);
  assert(ksl_process_desc_chain(oob_ring, 2, 2, mock_submit, &fail_ctx) == KSL_ERR_EINVAL);
  assert(fail_ctx.count == 0);

  /* 5. Fail closed with -ELOOP and ZERO partial submissions on cyclic chain */
  struct vring_desc loop_ring[2] = {
    {0x1000, 64, VRING_DESC_F_NEXT, 1},
    {0x2000, 64, VRING_DESC_F_NEXT, 0},
  };
  assert(ksl_process_desc_chain(loop_ring, 2, 0, mock_submit, &fail_ctx) == KSL_ERR_ELOOP);
  assert(fail_ctx.count == 0);

  /* 6. Callback-interleaved guest mutation during commit cannot corrupt staged snapshots */
  struct vring_desc mut_ring[4] = {
    {0x1000, 512,  VRING_DESC_F_NEXT, 2},
    {0x2000, 1024, 0,                 0},
    {0x3000, 256,  VRING_DESC_F_NEXT, 1},
    {0x4000, 128,  0,                 0},
  };
  struct audit_ctx mut_ctx = {0, 0, mut_ring, 4};
  assert(ksl_process_desc_chain(mut_ring, 4, 0, mock_submit, &mut_ctx) == 0);
  assert(mut_ctx.count == 3);
  assert(mut_ctx.total_bytes == 512 + 256 + 1024);

#if !defined(_WIN32)
  /* 7. TSan-clean concurrent racing guest mutator test with verified mutations */
  struct vring_desc race_ring[2] = {
    {0x1000, 256, 0, 0},
    {0x2000, 256, 0, 0},
  };
  struct race_args ra;
  ra.ring = race_ring;
  atomic_init(&ra.started, 0);
  atomic_init(&ra.stop, 0);
  atomic_init(&ra.mutations, 0);

  pthread_t th;
  assert(pthread_create(&th, NULL, guest_mutator_thread, &ra) == 0);
  while (!atomic_load_explicit(&ra.started, memory_order_acquire)) {
    sched_yield();
  }

  struct audit_ctx race_ctx = {0, 0, NULL, 0};
  size_t ok_runs = 0;
  size_t rej_runs = 0;
  for (int iter = 0; iter < 50000; ++iter) {
    int rc = ksl_process_desc_chain(race_ring, 2, 0, mock_submit, &race_ctx);
    assert(rc == 0 || rc == KSL_ERR_E2BIG);
    if (rc == 0) {
      ok_runs += 1;
    } else {
      rej_runs += 1;
    }
    if ((iter & 0xFF) == 0) {
      sched_yield();
    }
  }
  atomic_store_explicit(&ra.stop, 1, memory_order_release);
  assert(pthread_join(th, NULL) == 0);

  uint64_t total_muts = atomic_load_explicit(&ra.mutations, memory_order_relaxed);
  assert(total_muts > 0);
  assert(ok_runs > 0 && rej_runs > 0);
  printf("virtio-desc-audit: all 7 tests passed (concurrent mutations=%llu, accepted=%zu, rejected=%zu).\n",
         (unsigned long long)total_muts, ok_runs, rej_runs);
#else
  puts("virtio-desc-audit: all 6 fail-closed and callback-mutation tests passed.");
#endif
  return 0;
}
