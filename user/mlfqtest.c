#include "kernel/types.h"
#include "user/user.h"

// Six CPU-bound children with different burst/confidence values.
// Run with: make qemu SCHEDULER=MLFQ CPUS=2   then   mlfqtest &
int
main(int argc, char *argv[])
{
  int dur = argc > 1 ? atoi(argv[1]) : 1200;
  int burst[6] = {10, 10, 4, 8, 12, 16};
  int conf[6]  = {50, 50, 90, 90, 90, 90};

  for(int i = 0; i < 6; i++){
    if(fork() == 0){
      setburst(getpid(), burst[i], conf[i]);
      int start = uptime();
      unsigned long work = 0;
      while(uptime() - start < dur)
        work++;
      printf("child %d pid %d burst %d: work=%d\n",
             i, getpid(), burst[i], (int)(work / 1000));
      exit(0);
    }
  }
  for(int i = 0; i < 6; i++)
    wait(0);
  exit(0);
}