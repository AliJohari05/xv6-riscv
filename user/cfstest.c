#include "kernel/types.h"
#include "user/user.h"

#define MAXW 12

struct result {
  int nice;
  int cnt;
};

// Workers count for the same time with different nice values
// (0, 5, -5, 0, 5, -5, ...).
// usage: cfstest [ticks] [workers]
//   CPUS=1: the default 3 workers are enough (they all share one CPU).
//   CPUS>1: use MORE workers than CPUs (e.g. cfstest 300 6 with CPUS=2),
//           otherwise every worker gets its own CPU and nice has no effect.
int
main(int argc, char *argv[])
{
  int dur = argc > 1 ? atoi(argv[1]) : 300;
  int nw = argc > 2 ? atoi(argv[2]) : 3;
  int nices[3] = {0, 5, -5};
  int fds[2];
  int started = 0;

  if(dur <= 0 || nw <= 0 || nw > MAXW){
    fprintf(2, "usage: cfstest [ticks] [workers 1..%d]\n", MAXW);
    exit(1);
  }
  if(pipe(fds) < 0){
    fprintf(2, "cfstest: pipe failed\n");
    exit(1);
  }

  for(int i = 0; i < nw; i++){
    int pid = fork();

    if(pid < 0){
      fprintf(2, "cfstest: fork failed\n");
      break;
    }
    if(pid == 0){
      int nice = nices[i % 3];
      struct result r;

      close(fds[0]);
      if(setnice(getpid(), nice) < 0){
        fprintf(2, "cfstest: setnice(%d) failed\n", nice);
        exit(1);
      }
      int start = uptime();
      unsigned long cnt = 0;
      while(uptime() - start < dur)
        cnt++;
      r.nice = nice;
      r.cnt = (int)(cnt / 1000);
      if(write(fds[1], &r, sizeof(r)) != (int)sizeof(r)){
        fprintf(2, "cfstest: write failed\n");
        exit(1);
      }
      exit(0);
    }
    started++;
  }
  close(fds[1]);    // so read() returns 0 if a worker died without writing

  for(int i = 0; i < started; i++){
    if(wait(0) < 0){
      fprintf(2, "cfstest: wait failed\n");
      break;
    }
  }
  for(int i = 0; i < started; i++){
    struct result r;

    if(read(fds[0], &r, sizeof(r)) != (int)sizeof(r)){
      fprintf(2, "cfstest: missing result from a worker\n");
      exit(1);
    }
    printf("nice=%d count=%d\n", r.nice, r.cnt);
  }
  exit(0);
}