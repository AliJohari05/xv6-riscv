#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

extern struct proc proc[];

// Global lower bound of vruntime (like Linux' min_vruntime).
// Updated by pick_cfs(), read by set_runnable() in proc.c.
// Always accessed through cfs_get_min()/cfs_update_min(): protected by
// cfs_min_lock so that concurrent CPUs do not race on it.
// Lock order: p->lock may be held when cfs_min_lock is taken (never the
// opposite), and no other lock is taken while holding cfs_min_lock.
static uint64 cfs_min_vruntime = 0;
static struct spinlock cfs_min_lock;

void
cfs_init(void)
{
  initlock(&cfs_min_lock, "cfs_min");
}

uint64
cfs_get_min(void)
{
  uint64 v;

  acquire(&cfs_min_lock);
  v = cfs_min_vruntime;
  release(&cfs_min_lock);
  return v;
}

// Raise the lower bound to v (it never goes backwards).
void
cfs_update_min(uint64 v)
{
  acquire(&cfs_min_lock);
  if (v > cfs_min_vruntime)
    cfs_min_vruntime = v;
  release(&cfs_min_lock);
}

// Weights for nice -20 .. 19 (index = nice + 20).
static const int prio_to_weight[40] = {
  88761, 71755, 56483, 46273, 36291, 29154, 23254, 18705, 14949, 11916,
   9548,  7620,  6100,  4904,  3906,  3121,  2501,  1991,  1586,  1277,
   1024,   820,   655,   526,   423,   335,   272,   215,   172,   137,
    110,    87,    70,    56,    45,    36,    29,    23,    18,    15,
};

// Set the nice value (and weight) of process pid.
int
do_setnice(int pid, int nice)
{
  struct proc *p;

  if (nice < -20 || nice > 19)
    return -1;
  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if (p->pid == pid && p->state != UNUSED) {
      p->nice = nice;
      p->weight = prio_to_weight[nice + 20];
      release(&p->lock);
      return 0;
    }
    release(&p->lock);
  }
  return -1;
}

// Sum of the weights of all RUNNABLE and RUNNING processes.
int
cfs_total_weight(void)
{
  struct proc *q;
  int sum = 0;

  for (q = proc; q < &proc[NPROC]; q++) {
    acquire(&q->lock);
    if (q->state == RUNNABLE || q->state == RUNNING)
      sum += q->weight;
    release(&q->lock);
  }
  return sum;
}

// Choose the RUNNABLE process with the smallest vruntime (smaller pid on a tie).
// Returns with its lock held, or 0 if nothing can run.
struct proc *
pick_cfs(void)
{
  struct proc *p;
  int idx = -1, best_pid = 0, have_min = 0;
  uint64 best = 0, minv = 0;

  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if (p->state == RUNNABLE || p->state == RUNNING) {
      if (!have_min || p->vruntime < minv) {
        minv = p->vruntime;
        have_min = 1;
      }
    }
    if (p->state == RUNNABLE &&
        (idx < 0 || p->vruntime < best ||
         (p->vruntime == best && p->pid < best_pid))) {
      idx = p - proc;
      best = p->vruntime;
      best_pid = p->pid;
    }
    release(&p->lock);
  }
    if (have_min)
      cfs_update_min(minv);         // never goes backwards

  if (idx < 0)
    return 0;
  p = &proc[idx];
  acquire(&p->lock);
  if (p->state == RUNNABLE)
    return p;
  release(&p->lock);
  return 0;
}
// Called from sched_timer() with p->lock held, once per timer tick.
// Charges one tick to vruntime and tells whether the time slice is over.
//   vruntime += dt * 1024 / w            (scaled by VRT_SCALE)
//   slice     = max(MIN_GRAN, L * w / total_weight)
int
cfs_should_yield(struct proc *p, int total)
{
  int slice;

  if (total < p->weight)
    total = p->weight;
  p->vruntime += (uint64)NICE_0_WEIGHT * VRT_SCALE / p->weight;
  slice = CFS_LATENCY * p->weight / total;
  if (slice < CFS_MIN_GRAN)
    slice = CFS_MIN_GRAN;
  return p->quantum_ticks >= slice;
}