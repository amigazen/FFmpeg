/* setup.c - what emu.py's bare boot disk lacks: ENV: and T:. */
#include <stdio.h>
#define __USE_NEW_TIMEVAL__
#include <exec/types.h>
#include <dos/dos.h>
#include <proto/dos.h>

static int make(const char *name, const char *dir)
{
    BPTR lock = CreateDir((STRPTR)dir);

    if (!lock)
        return 0;
    UnLock(lock);
    lock = Lock((STRPTR)dir, SHARED_LOCK);
    return lock && AssignLock((STRPTR)name, lock);
}

int main(void)
{
    if (make("ENV", "RAM:Env") && make("T", "RAM:T"))
        return 0;
    printf("setup failed\n");
    return 20;
}
