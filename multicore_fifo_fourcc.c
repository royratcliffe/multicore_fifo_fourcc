/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026, Roy Ratcliffe, Northumberland, United Kingdom
 */

/*!
 * \file multicore_fifo_fourcc.c
 *
 * \brief Implements FOURCC-based message framing for the multicore FIFO.
 */
#include "multicore_fifo_fourcc.h"
#include "pico/multicore.h"

void multicore_fifo_push_fourcc_blocking(uint32_t fourcc, size_t arity) {
  multicore_fifo_push_blocking(MULTICORE_FIFO_FOURCC_FROM_WORD(fourcc) | MULTICORE_FIFO_WORD_FROM_ARITY(arity));
}

void multicore_fifo_push_fourcc_args_blocking(uint32_t fourcc, size_t arity, const uint32_t *args) {
  /*
   * Wait with interrupts enabled until the FIFO is ready to accept the
   * functor word, then disable interrupts for the duration of the push
   * to prevent interleaving with interrupt-driven FIFO writes, ensuring
   * the other core receives a coherent, complete message.
   *
   * This helps to mitigate interrupt latency issues that could arise if
   * the FIFO becomes ready while interrupts are disabled, which would
   * otherwise cause the push to block indefinitely.
   */
  while (!multicore_fifo_wready()) {
    tight_loop_contents();
  }
  uint32_t status = save_and_disable_interrupts();
  multicore_fifo_push_fourcc_blocking(fourcc, arity);
  while (arity--) {
    multicore_fifo_push_blocking(*args);
    args++;
  }
  restore_interrupts(status);
}

void multicore_fifo_push_fourcc_arg_blocking(uint32_t fourcc, uint32_t arg) {
  multicore_fifo_push_fourcc_args_blocking(fourcc, 1U, &arg);
}

int multicore_fifo_pop_fourcc_blocking(struct multicore_fifo_fourcc *fourcc) { return multicore_fifo_fill_fourcc(fourcc, multicore_fifo_pop_blocking()); }

int multicore_fifo_fill_fourcc(struct multicore_fifo_fourcc *fourcc, uint32_t word) {
  fourcc->words[fourcc->arity] = word;
  const size_t arity = multicore_fifo_fourcc_arity(fourcc);
  int rc = fourcc->arity - arity;
  if (rc < 0) {
    fourcc->arity++;
  } else {
    fourcc->arity = 0U;
  }
  return rc;
}
