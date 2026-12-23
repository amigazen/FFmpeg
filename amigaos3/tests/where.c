/* where.c - where are the FFmpeg tasks?  "where SECONDS FILE" waits, then
 * lists the code addresses on each one's stack, as module, hunk and offset;
 * where.py turns them into names (link with AC_SYMBOLS=1). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define __USE_NEW_TIMEVAL__
#include <exec/types.h>
#include <exec/execbase.h>
#include <dos/dosextens.h>
#include <proto/exec.h>
#include <proto/dos.h>

struct Hunk { const char *mod; int n; ULONG from, to; };
static struct Hunk hunk[30000];
static int nhunks;
static struct { char name[32]; ULONG state, wait, recvd, hit[60]; int n; } task[24];
static int ntasks;

static void add(const char *mod, BPTR seg)
{
    int n = 0;
    while (seg && nhunks < 30000) {
        ULONG *p = BADDR(seg);
        hunk[nhunks].mod = mod;
        hunk[nhunks].n = n++;
        hunk[nhunks].from = (ULONG)(p + 1);
        hunk[nhunks++].to = (ULONG)p + p[-1] - 4;
        seg = p[0];
    }
}

static struct Hunk *find(ULONG a)
{
    int i;
    for (i = 0; i < nhunks; i++)
        if (a >= hunk[i].from && a < hunk[i].to)
            return &hunk[i];
    return NULL;
}

static void look(struct List *l, int state)
{
    struct Task *t;
    for (t = (struct Task *)l->lh_Head; t->tc_Node.ln_Succ && ntasks < 24;
         t = (struct Task *)t->tc_Node.ln_Succ) {
        struct Process *p = (struct Process *)t;
        ULONG *sp = t->tc_SPReg, *end = sp + 3000;
        int k = ntasks;
        if (t->tc_Node.ln_Type != NT_PROCESS)
            continue;
        if (!p->pr_CLI && strcmp(t->tc_Node.ln_Name, "FFmpeg thread"))
            continue;
        strncpy(task[k].name, t->tc_Node.ln_Name, 31);
        task[k].state = state;
        task[k].wait = t->tc_SigWait;
        task[k].recvd = t->tc_SigRecvd;
        for (; sp < end && task[k].n < 60; sp = (ULONG *)((char *)sp + 2))
            if (!(*sp & 1) && find(*sp))
                task[k].hit[task[k].n++] = *sp;
        ntasks++;
    }
}

int main(int argc, char **argv)
{
    struct Node *n;
    FILE *f;
    int i, j;
    struct Process *p;

    Delay(atoi(argv[1]) * 50);
    Forbid();
    for (n = SysBase->LibList.lh_Head; n->ln_Succ; n = n->ln_Succ)
        if (!strncmp(n->ln_Name, "av", 2) || !strncmp(n->ln_Name, "sw", 2))
            add(n->ln_Name, *(BPTR *)((char *)n + 36));
    for (i = 1; i < 6; i++) {
        p = (struct Process *)FindCliProc(i);
        if (p && p != (struct Process *)FindTask(NULL) && p->pr_CLI)
            add("program", ((struct CommandLineInterface *)BADDR(p->pr_CLI))->cli_Module);
    }
    look(&SysBase->TaskReady, 'R');
    look(&SysBase->TaskWait, 'W');
    Permit();
    f = fopen(argv[2], "w");
    fprintf(f, "%d hunks\n", nhunks);
    for (i = 0; i < ntasks; i++) {
        fprintf(f, "task %s %c wait %lx recvd %lx\n", task[i].name,
                (int)task[i].state, task[i].wait, task[i].recvd);
        for (j = 0; j < task[i].n; j++) {
            struct Hunk *h = find(task[i].hit[j]);
            fprintf(f, "%s %d %lx\n", h->mod, h->n, task[i].hit[j] - h->from);
        }
    }
    fclose(f);
    return 0;
}
