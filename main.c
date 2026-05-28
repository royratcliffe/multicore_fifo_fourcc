#include "multicore_fifo_fourcc.h"

#include "pico/multicore.h"
#include "pico/stdlib.h"

#include <stdio.h>

static struct multicore_fifo_fourcc core0_fourcc;

static void core0_sio_irq(void);

static void core1_entry(void);

int main() {
  stdio_init_all();

  multicore_fifo_drain();
  irq_set_exclusive_handler(SIO_FIFO_IRQ_NUM(0), core0_sio_irq);
  irq_set_enabled(SIO_FIFO_IRQ_NUM(0), true);
  multicore_launch_core1(core1_entry);

  for (;;) {
    tight_loop_contents();
  }
}

static void core0_sio_irq(void) {
  while (multicore_fifo_rvalid()) {
    if (multicore_fifo_pop_fourcc_blocking(&core0_fourcc) == 0) {
      const uint32_t cccc = multicore_fifo_fourcc_peek(&core0_fourcc);
      const size_t arity = multicore_fifo_fourcc_arity(&core0_fourcc);
      const uint32_t *const args = multicore_fifo_fourcc_args(&core0_fourcc);

      printf("Received FOURCC by core %u: %c%c%c%c with arity %zu and args:",
             /* by core */ get_core_num(),
             /* first FOURCC */ (cccc >> 24) & 0xFF,
             /* second FOURCC */ (cccc >> 16) & 0xFF,
             /* third FOURCC */ (cccc >> 8) & 0xFF,
             /* fourth FOURCC */ cccc & 0xFF, arity);
      for (size_t i = 0; i < arity; ++i) {
        printf(" 0x%08x", args[i]);
      }
      printf("\n");

      switch (cccc) {
      case MULTICORE_FIFO_FOURCC('C', 'O', 'R', '1'):
        switch (arity) {
        case 0:
          printf("Core 1 has started.\n");
        }
        break;
      case MULTICORE_FIFO_FOURCC('T', 'I', 'C', 'K'):
        switch (arity) {
        case 1:
          printf("Core 1 ticked at %u microseconds.\n", args[0]);
        }
        break;
      case MULTICORE_FIFO_FOURCC('D', 'E', 'A', 'D'):
        switch (arity) {
        case 0:
          printf("Core 1 is dead.\n");
          multicore_reset_core1();
          multicore_launch_core1(core1_entry);
        }
        break;
      default:
        printf("Unknown FOURCC received.\n");
      }
    }
  }
  multicore_fifo_clear_irq();
}

static void core1_entry(void) {
  multicore_fifo_push_fourcc_blocking(MULTICORE_FIFO_FOURCC('C', 'O', 'R', '1'), 0);
  for (size_t count = 3U; count; count--) {
    sleep_ms(1000);
    multicore_fifo_push_fourcc_arg_blocking(MULTICORE_FIFO_FOURCC('T', 'I', 'C', 'K'), time_us_32());
  }
  multicore_fifo_push_fourcc_blocking(MULTICORE_FIFO_FOURCC('D', 'E', 'A', 'D'), 0);
}
