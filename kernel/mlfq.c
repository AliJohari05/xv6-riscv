#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

extern struct proc proc[];

static struct spinlock rand_lock;
static uint64 rand_state = 2026;        // fixed seed: reproducible tests
static int rr_last = 0;                 // last index served in queue 1

void
mlfq_init(void)
{
  initlock(&rand_lock, "rand");
}

// Linear congruential generator:
//   x(n+1) = (a * x(n) + c) mod m,  a = 1103515245, c = 12345, m = 2^31
// Returns a number in [0, 99].
static int
rand100(void)
{
  uint64 r;

  acquire(&rand_lock);
  rand_state = (1103515245UL * rand_state + 12345UL) & 0x7fffffffUL;
  r = rand_state;
  release(&rand_lock);
  return (int)((r >> 16) % 100);        // use the high bits
}

// Set Time Burst and Confidence of process pid.
int
do_setburst(int pid, int burst, int conf)
{
  struct proc *p;

  if (burst <= 0 || conf < 0 || conf > 100)
    return -1;
  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if (p->pid == pid && p->state != UNUSED) {
      p->burst = burst;
      p->confidence = conf;
      release(&p->lock);
      return 0;
    }
    release(&p->lock);
  }
  return -1;
}

// Called from sched_timer() with p->lock held.
// Queue 1 yields after QUANTUM_RR ticks, queue 2 after SJF_QUANTUM ticks
// (a new decision round), queue 3 (FCFS) is never preempted by the clock.
int
mlfq_should_yield(struct proc *p)
{
  if (p->queue == 1 && p->quantum_ticks >= QUANTUM_RR)
    return 1;
  if (p->queue == 2 && p->quantum_ticks >= SJF_QUANTUM)
    return 1;
  return 0;
}

// Choose the next process. Returns with the chosen process' lock held
// (its state is RUNNABLE), or 0 if nothing can run.
struct proc *
pick_mlfq(void)
{
  struct proc *p;
  int idx = -1, q = 0;

  // ---- queue 1: round robin, continue after the last served index ----
  for (int i = 1; i <= NPROC; i++) {
    int k = (rr_last + i) % NPROC;
    acquire(&proc[k].lock);
    int ok = (proc[k].state == RUNNABLE && proc[k].queue == 1);
    release(&proc[k].lock);
    if (ok) {
      idx = k;
      q = 1;
      rr_last = k;
      break;
    }
  }

  // ---- queue 2: approximate shortest job first ----
  if (idx < 0) {
    int ids[NPROC], bursts[NPROC], confs[NPROC], n = 0;

    for (p = proc; p < &proc[NPROC]; p++) {
      acquire(&p->lock);
      if (p->state == RUNNABLE && p->queue == 2) {
        ids[n] = p - proc;
        bursts[n] = p->burst;
        confs[n] = p->confidence;
        n++;
      }
      release(&p->lock);
    }
    // insertion sort by burst, ascending
    for (int i = 1; i < n; i++) {
      int id = ids[i], b = bursts[i], c = confs[i], j = i - 1;
      while (j >= 0 && bursts[j] > b) {
        ids[j + 1] = ids[j];
        bursts[j + 1] = bursts[j];
        confs[j + 1] = confs[j];
        j--;
      }
      ids[j + 1] = id;
      bursts[j + 1] = b;
      confs[j + 1] = c;
    }
    // random number <= confidence selects the process; the last one always runs
    for (int i = 0; i < n; i++) {
      if (i == n - 1 || rand100() <= confs[i]) {
        idx = ids[i];
        q = 2;
        break;
      }
    }
  }

  // ---- queue 3: first come first served (earliest queue_enter) ----
  if (idx < 0) {
    uint64 best = 0;

    for (p = proc; p < &proc[NPROC]; p++) {
      acquire(&p->lock);
      if (p->state == RUNNABLE && p->queue == 3 &&
          (idx < 0 || p->queue_enter < best)) {
        idx = p - proc;
        best = p->queue_enter;
        q = 3;
      }
      release(&p->lock);
    }
  }

  if (idx < 0)
    return 0;
  p = &proc[idx];
  acquire(&p->lock);
  if (p->state == RUNNABLE && p->queue == q)
    return p;
  release(&p->lock);
  return 0;             // another CPU took it; scheduler() tries again
}

// Aging. Called once per real tick (CPU 0, from clockintr).
// A RUNNABLE process that waits AGING_LIMIT ticks moves one queue up.
void
aging_tick(void)
{
  struct proc *p;

  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if (p->state == RUNNABLE) {
      p->wait_ticks++;
      if (p->queue > 1 && p->wait_ticks >= AGING_LIMIT) {
        p->queue--;
        p->wait_ticks = 0;
        p->queue_enter = ticks;
      }
    }
    release(&p->lock);
  }
}