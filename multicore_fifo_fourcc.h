/*
 * SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: 2026, Roy Ratcliffe, Northumberland, United Kingdom
 */

/*!
 * \file multicore_fifo_fourcc.h
 *
 * \brief Defines FOURCC-based message framing for the RP2040 multicore FIFO.
 *
 * \details Provides macros to build and decode FOURCC codes, encode payload
 * arity in the high bits of each character, and push/pop complete messages
 * atomically over the multicore FIFO.
 */
#ifndef MULTICORE_FIFO_FOURCC_H
#define MULTICORE_FIFO_FOURCC_H

#include <stddef.h>
#include <stdint.h>

/*!
 * \brief Creates a FOURCC word from four 7-bit characters.
 *
 * \param a Most significant byte.
 * \param b Second byte.
 * \param c Third byte.
 * \param d Least significant byte.
 */
#define MULTICORE_FIFO_FOURCC(a, b, c, d) \
  (((uint32_t)((a) & 0x7f) << 24) | ((uint32_t)((b) & 0x7f) << 16) | ((uint32_t)((c) & 0x7f) << 8) | (uint32_t)((d) & 0x7f))

/*!
 * \brief Masks out arity bits to extract the bare FOURCC code from a word.
 */
#define MULTICORE_FIFO_FOURCC_FROM_WORD(word) ((word) & 0x7f7f7f7fUL)

/*!
 * \brief Computes the shift that places arity bit \p bit into a FOURCC high-bit position.
 *
 * \param bit Arity bit index (0–3).
 *
 * \return Shift amount for bit \p bit.
 *
 * \details Places each arity bit at the high bit of one FOURCC character:
 *
 * - Bit 0 → position 7  (shift = 7)
 * - Bit 1 → position 15 (shift = 14)
 * - Bit 2 → position 23 (shift = 21)
 * - Bit 3 → position 31 (shift = 28)
 *
 * For arity 3 (0b011), bits 7 and 15 are set, yielding 0x00008080.
 */
#define MULTICORE_FIFO_FOURCC_ARITY_BIT_SHIFT(bit) ((((bit) & 0xf) << 3) + 7 - ((bit) & 0xf))

/*!
 * \brief Encodes a 4-bit payload arity into the high-bit positions of a FOURCC word.
 *
 * \param arity Payload arity in words (0–15).
 *
 * \return A 32-bit mask to OR with a bare FOURCC code.
 */
#define MULTICORE_FIFO_WORD_FROM_ARITY(arity)                                                                                      \
  ((((arity) & 0x8) << MULTICORE_FIFO_FOURCC_ARITY_BIT_SHIFT(3)) | (((arity) & 0x4) << MULTICORE_FIFO_FOURCC_ARITY_BIT_SHIFT(2)) | \
   (((arity) & 0x2) << MULTICORE_FIFO_FOURCC_ARITY_BIT_SHIFT(1)) | (((arity) & 0x1) << MULTICORE_FIFO_FOURCC_ARITY_BIT_SHIFT(0)))

/*!
 * \brief Decodes the 4-bit payload arity from the high-bit positions of a FOURCC word.
 *
 * \param word A FOURCC word with arity encoded in its high bits.
 *
 * \return Payload arity in words.
 */
#define MULTICORE_FIFO_ARITY_FROM_WORD(word)                                                                                     \
  ((((word) >> MULTICORE_FIFO_FOURCC_ARITY_BIT_SHIFT(3)) & 0x8) | (((word) >> MULTICORE_FIFO_FOURCC_ARITY_BIT_SHIFT(2)) & 0x4) | \
   (((word) >> MULTICORE_FIFO_FOURCC_ARITY_BIT_SHIFT(1)) & 0x2) | (((word) >> MULTICORE_FIFO_FOURCC_ARITY_BIT_SHIFT(0)) & 0x1))

/*!
 * \brief Holds the decoder state and buffer for one FOURCC message.
 */
struct multicore_fifo_fourcc {
  /*!
   * \brief Decoder state: counts words received so far for the current message.
   *
   * \details The arity bits in the first functor word set the expected total.
   * The field increments as each word arrives:
   *
   * - 0: idle, ready to accept a new functor word.
   * - 1 to total−1: accumulating payload words.
   * - equals total: message complete, ready to dispatch.
   */
  size_t arity;

  /*!
   * \brief Message buffer: words[0] carries the functor; words[1..arity] carry the payload.
   */
  uint32_t words[16];
};

/*!
 * \brief Pushes the FOURCC functor word (with encoded arity) into the multicore FIFO.
 *
 * \param fourcc FOURCC code to push.
 * \param arity  Number of payload words to follow (0–15); encodes this value
 *               into the high bit of each FOURCC character.
 *
 * \warning Does \b not push payload words. The caller must push \p arity additional
 * words immediately after, creating a critical section that spans both operations.
 */
void multicore_fifo_push_fourcc_blocking(uint32_t fourcc, size_t arity);

/*!
 * \brief Pushes the FOURCC functor word and all payload words atomically.
 *
 * \param fourcc FOURCC code to push.
 * \param arity  Number of payload words (0–15).
 * \param args   Array of \p arity 32-bit payload words.
 *
 * \note Disables interrupts for the duration of the push to prevent
 * interleaving with interrupt-driven FIFO writes, ensuring the other
 * core receives a coherent, complete message.
 */
void multicore_fifo_push_fourcc_args_blocking(uint32_t fourcc, size_t arity, const uint32_t *args);

/*!
 * \brief Pushes a FOURCC code and a single payload word (convenience wrapper, arity 1).
 *
 * \param fourcc FOURCC code to push.
 * \param arg    The 32-bit payload word.
 *
 * \note Delegates to \c multicore_fifo_push_fourcc_args_blocking with arity 1.
 */
void multicore_fifo_push_fourcc_arg_blocking(uint32_t fourcc, uint32_t arg);

/*!
 * \brief Blocks until one word arrives, then feeds it to the FOURCC decoder.
 *
 * \param fourcc Decoder state to update.
 *
 * \return 0 when the decoder assembles a complete message; negative while
 *         still accumulating words.
 */
int multicore_fifo_pop_fourcc_blocking(struct multicore_fifo_fourcc *fourcc);

/*!
 * \brief Feeds one word into the FOURCC decoder.
 *
 * \param fourcc Decoder state to update.
 * \param word   Next word from the FIFO. Supply the functor word first;
 *               subsequent calls deliver payload words.
 *
 * \return 0 when the decoder assembles a complete message; negative while
 *         still accumulating words.
 */
int multicore_fifo_fill_fourcc(struct multicore_fifo_fourcc *fourcc, uint32_t word);

/*!
 * \brief Returns the bare FOURCC code without modifying the decoder state.
 */
static inline uint32_t multicore_fifo_fourcc_peek(const struct multicore_fifo_fourcc *fourcc) { return MULTICORE_FIFO_FOURCC_FROM_WORD(fourcc->words[0]); }

/*!
 * \brief Returns the payload arity from the decoder's functor word.
 */
static inline size_t multicore_fifo_fourcc_arity(const struct multicore_fifo_fourcc *fourcc) { return MULTICORE_FIFO_ARITY_FROM_WORD(fourcc->words[0]); }

/*!
 * \brief Returns a pointer to the first payload word.
 */
static inline const uint32_t *multicore_fifo_fourcc_args(const struct multicore_fifo_fourcc *fourcc) { return fourcc->words + 1; }

#endif /* MULTICORE_FIFO_FOURCC_H */
