#include "kernel/types.h"
#include "kernel/param.h"
#include "kernel/pinfo.h"
#include "user/user.h"

// Define the enum here so that the compiler recognizes the state names
enum procstate { UNUSED, USED, SLEEPING, RUNNABLE, RUNNING, ZOMBIE };

// Static array: the user stack is only one page
static struct pinfo procs[NPROC];

static char *states[] = {
    [UNUSED]   "UNUSED",
    [USED]     "USED",
    [SLEEPING] "SLEEPING",
    [RUNNABLE] "RUNNABLE",
    [RUNNING]  "RUNNING",
    [ZOMBIE]   "ZOMBIE"
};

int
main(int argc, char *argv[])
{
    int n = getprocs(procs, NPROC);

    if(n < 0){
        fprintf(2, "ps: getprocs failed\n");
        exit(1);
    }

    printf("PID\tPPID\tSTATE\t\tSIZE\tQ\tWAIT\tBURST\tCONF\tNICE\tVRT\tNAME\n");

    for(int i = 0; i < n; i++){
        if(procs[i].state == UNUSED) continue;

        printf("%d\t%d\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%s\n",
               procs[i].pid,
               procs[i].ppid,
               states[procs[i].state],
               (int)procs[i].sz,
               procs[i].queue,
               procs[i].wait_ticks,
               procs[i].burst,
               procs[i].confidence,
               procs[i].nice,
               (int)procs[i].vruntime,
               procs[i].name);
    }

    exit(0);
}