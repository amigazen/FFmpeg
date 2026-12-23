/*
 * math.c - correct IEEE arithmetic from the system's math libraries.
 *
 * AC's float and double operations call mathieeesingbas, mathieeedoubbas
 * and mathieeedoubtrans.library.  On a machine with an FPU these use it in
 * the mode the task is in, and each sets another mode when it is opened:
 * 3.1's doubbas double precision rounded to zero, singbas single precision
 * (which then also cuts doubles), 3.1.4's extended rounded to zero; a new
 * task has extended.  So open all three first, then give each task double
 * precision, round to nearest.  IEEESPFix and IEEEDPFix count on rounding
 * to zero in some versions: they are replaced.
 *
 * In the A1200, A4000 and CD32 ROMs of 3.1, IEEESPMul and IEEESPDiv crash
 * on a machine without FPU: they are replaced too.
 *
 * AC's runtime allows a program to store bases of its own; ours are copies
 * of the jump tables, so nothing changes for other programs.
 */
#include <string.h>

#define __USE_NEW_TIMEVAL__
#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/libraries.h>
#include <proto/exec.h>

#define FUNCS 16                        /* to LVO -96, Ceil */
#define ROUND_NEAREST_DOUBLE 0x80L

struct vector { UWORD jmp; void *fn; };
struct table {
    struct vector v[FUNCS];             /* v[FUNCS - n] is LVO -6 * n */
    UBYTE lib[64];                      /* the start of the library base */
};
#define FIX 5
#define MUL 13
#define DIV 14

extern struct Library *MathIeeeSingBasBase, *MathIeeeDoubBasBase,
                      *MathIeeeDoubTransBase;
void ff_set_fpcr(long mode);            /* fpcr.s */

static struct Library *singbas, *doubbas, *doubtrans;
static struct table sp, dp;
static int fpu;

union single { float f; ULONG l; };

/* To a long, toward zero; the largest one if it does not fit. */
static LONG fix(ULONG mant, int exp, ULONG sign)
{
    if (exp < 0)
        return 0;
    if (exp > 30)
        return sign ? (LONG)0x80000000UL : 0x7FFFFFFFL;
    mant >>= 31 - exp;
    return sign ? -(LONG)mant : (LONG)mant;
}

static LONG __asm single_fix(register __d0 ULONG a)
{
    return fix(a << 8 | 0x80000000UL, (int)(a >> 23 & 0xFF) - 127,
               a & 0x80000000UL);
}

static LONG __asm double_fix(register __d0 ULONG hi, register __d1 ULONG lo)
{
    return fix(hi << 11 | lo >> 21 | 0x80000000UL,
               (int)(hi >> 20 & 0x7FF) - 1023, hi & 0x80000000UL);
}

/* A double has room to spare: rounding twice gives the exact result. */
static ULONG __asm single_mul(register __d0 ULONG a, register __d1 ULONG b)
{
    union single x, y;
    double d;

    x.l = a;
    y.l = b;
    d = x.f;
    d *= (double)y.f;
    x.f = (float)d;
    return x.l;
}

static ULONG __asm single_div(register __d0 ULONG a, register __d1 ULONG b)
{
    union single x, y;
    double d;

    x.l = a;
    y.l = b;
    d = x.f;
    d /= (double)y.f;
    x.f = (float)d;
    return x.l;
}

static struct Library *copy(struct table *t, struct Library *real)
{
    ULONG size = real->lib_PosSize;

    memcpy(t->v, (char *)real - sizeof(t->v), sizeof(t->v));
    memcpy(t->lib, real, size < sizeof(t->lib) ? size : sizeof(t->lib));
    return (struct Library *)t->lib;
}

/* For each task that computes, before it does. */
void ff_math_task(void)
{
    if (fpu)
        ff_set_fpcr(ROUND_NEAREST_DOUBLE);
}

void ff_math_exit(void)
{
    if (doubtrans)
        CloseLibrary(doubtrans);
    if (doubbas)
        CloseLibrary(doubbas);
    if (singbas)
        CloseLibrary(singbas);
    singbas = doubbas = doubtrans = NULL;
    if (fpu)
        ff_set_fpcr(0);
}

/* The name of a missing library, or NULL. */
const char *ff_math_init(void)
{
    if (!(singbas = OpenLibrary("mathieeesingbas.library", 0)))
        return "mathieeesingbas.library";
    if (!(doubbas = OpenLibrary("mathieeedoubbas.library", 0)))
        return "mathieeedoubbas.library";
    if (!(doubtrans = OpenLibrary("mathieeedoubtrans.library", 0)))
        return "mathieeedoubtrans.library";
    fpu = (SysBase->AttnFlags & (AFF_68881 | AFF_68882 | AFF_FPU40)) != 0;

    MathIeeeDoubTransBase = doubtrans;
    MathIeeeDoubBasBase = copy(&dp, doubbas);
    MathIeeeSingBasBase = copy(&sp, singbas);
    dp.v[FUNCS - FIX].fn = (void *)double_fix;
    sp.v[FUNCS - FIX].fn = (void *)single_fix;
    if (singbas->lib_Version == 40 && !(SysBase->AttnFlags & AFF_68881)) {
        sp.v[FUNCS - MUL].fn = (void *)single_mul;
        sp.v[FUNCS - DIV].fn = (void *)single_div;
    }
    CacheClearU();
    ff_math_task();
    return NULL;
}
