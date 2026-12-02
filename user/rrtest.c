#include "kernel/types.h"
#include "user/user.h"

// Three CPU-bound children; run with: make qemu CPUS=1  (RR scheduler)
int
main(void)
{
  for(int i = 0; i < 3; i++){
    if(fork() == 0){
      int start = uptime();
      while(uptime() - start < 100)
        ;
      exit(0);
    }
  }
  for(int i = 0; i < 3; i++)
    wait(0);
  exit(0);
}