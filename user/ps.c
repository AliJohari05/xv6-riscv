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

// Fixed column widths shared by the header and every row.
// xv6's printf has no width specifiers (like %5d), so we pad by hand.
#define W_PID    4
#define W_PPID   4
#define W_STATE  8
#define W_SIZE   7
#define W_Q      1
#define W_WAIT   5
#define W_BURST  5
#define W_CONF   4
#define W_NICE   4
#define W_VRT    6
#define GAP      2   // spaces between two columns

// Number of characters needed to print n (including a minus sign).
static int
numlen(int n)
{
    int len = 1;

    if(n < 0){
        len++;
        n = -n;
    }
    while(n >= 10){
        len++;
        n /= 10;
    }
    return len;
}

// Print n spaces.
static void
pad(int n)
{
    while(n-- > 0)
        printf(" ");
}

// Print a number left-aligned in a column of the given width, then the gap.
static void
printnum(int n, int width)
{
    int sp = width - numlen(n);

    if(sp < 0)
        sp = 0;
    printf("%d", n);
    pad(sp + GAP);
}

// Print a string left-aligned in a column of the given width, then the gap.
static void
printstr(char *s, int width)
{
    int sp = width - (int)strlen(s);

    if(sp < 0)
        sp = 0;
    printf("%s", s);
    pad(sp + GAP);
}

int
main(int argc, char *argv[])
{
    int n = getprocs(procs, NPROC);

    if(n < 0){
        fprintf(2, "ps: getprocs failed\n");
        exit(1);
    }

    // Header: same widths as the rows below.
    printstr("PID",   W_PID);
    printstr("PPID",  W_PPID);
    printstr("STATE", W_STATE);
    printstr("SIZE",  W_SIZE);
    printstr("Q",     W_Q);
    printstr("WAIT",  W_WAIT);
    printstr("BURST", W_BURST);
    printstr("CONF",  W_CONF);
    printstr("NICE",  W_NICE);
    printstr("VRT",   W_VRT);
    printf("NAME\n");

    for(int i = 0; i < n; i++){
        // Skip unused processes if necessary
        if(procs[i].state == UNUSED) continue;

        printnum(procs[i].pid,  W_PID);
        printnum(procs[i].ppid, W_PPID);
        printstr(states[procs[i].state], W_STATE);
        printnum((int)procs[i].sz, W_SIZE);
        printnum(procs[i].queue,      W_Q);
        printnum(procs[i].wait_ticks, W_WAIT);
        printnum(procs[i].burst,      W_BURST);
        printnum(procs[i].confidence, W_CONF);
        printnum(procs[i].nice,       W_NICE);
        printnum((int)procs[i].vruntime, W_VRT);
        printf("%s\n", procs[i].name);
    }

    exit(0);
}