/*
 * stdatomic.h - C11 atomics for one CPU.  All types are 32 bits wide, even
 * the 64-bit ones, as in FFmpeg's compat/atomics for 32-bit systems, so a
 * plain load or store is atomic; the rest runs under Forbid(), which
 * also holds between a program and the libraries it shares objects with.
 */
#ifndef FF_AMIGA_STDATOMIC_H
#define FF_AMIGA_STDATOMIC_H

#include <stddef.h>
#include <stdint.h>

typedef volatile intptr_t atomic_flag, atomic_bool, atomic_char, atomic_schar,
    atomic_uchar, atomic_short, atomic_ushort, atomic_int, atomic_uint,
    atomic_long, atomic_ulong, atomic_llong, atomic_ullong,
    atomic_wchar_t, atomic_int_least8_t,
    atomic_uint_least8_t, atomic_int_least16_t, atomic_uint_least16_t,
    atomic_int_least32_t, atomic_uint_least32_t,
    atomic_int_least64_t, atomic_uint_least64_t, atomic_int_fast8_t,
    atomic_uint_fast8_t, atomic_int_fast16_t, atomic_uint_fast16_t,
    atomic_int_fast32_t, atomic_uint_fast32_t,
    atomic_int_fast64_t, atomic_uint_fast64_t, atomic_intptr_t,
    atomic_uintptr_t, atomic_size_t, atomic_ptrdiff_t;

typedef enum {
    memory_order_relaxed, memory_order_consume, memory_order_acquire,
    memory_order_release, memory_order_acq_rel, memory_order_seq_cst
} memory_order;

intptr_t ff_atomic_exchange(volatile intptr_t *p, intptr_t v);
int      ff_atomic_cas(volatile intptr_t *p, intptr_t *expected, intptr_t v);
intptr_t ff_atomic_add(volatile intptr_t *p, intptr_t v);
intptr_t ff_atomic_or(volatile intptr_t *p, intptr_t v);
intptr_t ff_atomic_xor(volatile intptr_t *p, intptr_t v);
intptr_t ff_atomic_and(volatile intptr_t *p, intptr_t v);

#define ATOMIC_FLAG_INIT 0
#define ATOMIC_VAR_INIT(v) (v)
#define FF_A(p) ((volatile intptr_t *)(p))

#define atomic_init(p, v)              (*(p) = (v))
#define atomic_store(p, v)             (*(p) = (v))
#define atomic_store_explicit(p, v, o) (*(p) = (v))
#define atomic_load(p)                 (*(p))
#define atomic_load_explicit(p, o)     (*(p))
#define atomic_thread_fence(o)         ((void)0)
#define atomic_signal_fence(o)         ((void)0)
#define atomic_is_lock_free(p)         0

#define atomic_exchange(p, v)  ff_atomic_exchange(FF_A(p), (intptr_t)(v))
#define atomic_fetch_add(p, v) ff_atomic_add(FF_A(p), (intptr_t)(v))
#define atomic_fetch_sub(p, v) ff_atomic_add(FF_A(p), -(intptr_t)(v))
#define atomic_fetch_or(p, v)  ff_atomic_or(FF_A(p), (intptr_t)(v))
#define atomic_fetch_xor(p, v) ff_atomic_xor(FF_A(p), (intptr_t)(v))
#define atomic_fetch_and(p, v) ff_atomic_and(FF_A(p), (intptr_t)(v))
#define atomic_compare_exchange_strong(p, e, v) \
    ff_atomic_cas(FF_A(p), (intptr_t *)(e), (intptr_t)(v))
#define atomic_compare_exchange_weak(p, e, v) \
    atomic_compare_exchange_strong(p, e, v)

#define atomic_exchange_explicit(p, v, o)  atomic_exchange(p, v)
#define atomic_fetch_add_explicit(p, v, o) atomic_fetch_add(p, v)
#define atomic_fetch_sub_explicit(p, v, o) atomic_fetch_sub(p, v)
#define atomic_fetch_or_explicit(p, v, o)  atomic_fetch_or(p, v)
#define atomic_fetch_xor_explicit(p, v, o) atomic_fetch_xor(p, v)
#define atomic_fetch_and_explicit(p, v, o) atomic_fetch_and(p, v)
#define atomic_compare_exchange_strong_explicit(p, e, v, s, f) \
    atomic_compare_exchange_strong(p, e, v)
#define atomic_compare_exchange_weak_explicit(p, e, v, s, f) \
    atomic_compare_exchange_strong(p, e, v)

#define atomic_flag_test_and_set(p)             atomic_exchange(p, 1)
#define atomic_flag_test_and_set_explicit(p, o) atomic_exchange(p, 1)
#define atomic_flag_clear(p)                    atomic_store(p, 0)
#define atomic_flag_clear_explicit(p, o)        atomic_store(p, 0)

#endif
