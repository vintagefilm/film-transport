/**
  * Heap for newlib, growing up from the linker symbol `end`.
  */
#include <errno.h>
#include <stdint.h>

extern uint8_t _end;
extern uint8_t _estack;

void *_sbrk(ptrdiff_t incr)
{
  static uint8_t *heap = 0;
  uint8_t *prev;

  if (heap == 0) {
    heap = &_end;
  }
  prev = heap;

  /* Leave the stack its reserved region (see the linker script). */
  if (heap + incr + 0x800 > &_estack) {
    errno = ENOMEM;
    return (void *)-1;
  }
  heap += incr;
  return prev;
}
