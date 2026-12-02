#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

extern struct proc proc[];

// Global lower bound of vruntime (like Linux' min_vruntime).
// Updated by pick_cfs(), used by set_runnable() in proc.c.
uint64 cfs_min_vruntime = 0;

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