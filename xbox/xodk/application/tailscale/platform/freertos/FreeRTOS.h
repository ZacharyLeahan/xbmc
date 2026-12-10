#pragma once
// MicroLink uses this lock only around its in-memory NaCl shared-key cache.
#include <stdatomic.h>
#include <windows.h>

typedef atomic_flag portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED ATOMIC_FLAG_INIT
static inline void taskENTER_CRITICAL(portMUX_TYPE* lock)
{
  while (atomic_flag_test_and_set_explicit(lock, memory_order_acquire))
    Sleep(1);
}
static inline void taskEXIT_CRITICAL(portMUX_TYPE* lock)
{
  atomic_flag_clear_explicit(lock, memory_order_release);
}
