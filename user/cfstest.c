#include "kernel/types.h"
#include "user/user.h"

struct result {
  int nice;
  int cnt;
};

// Three CPU-bound children with different nice values count for the same time.
// Run with: make qemu SCHEDULER=CFS CPUS=1   then   cfstest
int
main(int argc, char *argv[])
{
  int dur = argc > 1 ? atoi(argv[1]) : 300;
  int nices[3] = {0, 5, -5};
  int fds[2];

  pipe(fds);
  for(int i = 0; i < 3; i++){
    if(fork() == 0){
      setnice(getpid(), nices[i]);
      int start = uptime();
      unsigned long cnt = 0;
      while(uptime() - start < dur)
        cnt++;
      struct result r;
      r.nice = nices[i];
      r.cnt = (int)(cnt / 1000);
      write(fds[1], &r, sizeof(r));
      exit(0);
    }
  }
  for(int i = 0; i < 3; i++)
    wait(0);
  for(int i = 0; i < 3; i++){
    struct result r;
    read(fds[0], &r, sizeof(r));
    printf("nice=%d count=%d\n", r.nice, r.cnt);
  }
  exit(0);
}