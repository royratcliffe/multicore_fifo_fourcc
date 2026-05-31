# multicore_fifo_fourcc

FOURCC-based message framing for the RP2040/RP2350 multicore FIFO.

## Overview

The Raspberry Pi Pico's two cores communicate via a hardware FIFO that transfers one 32-bit word at a time. This library builds a lightweight structured-message protocol on top of that raw FIFO using [FOURCC](https://en.wikipedia.org/wiki/FourCC) codes as message identifiers (functors), with up to 15 additional 32-bit payload words (arguments) per message.

Each message is encoded as:

```
[ functor word ] [ arg 0 ] [ arg 1 ] ... [ arg N-1 ]
```

The functor word packs a four-character ASCII code into the lower 7 bits of each byte, and encodes the payload arity (0–15) by setting the high bit of each of those bytes:

| Bits | Meaning |
|------|---------|
| 31   | arity bit 3 |
| 30–24 | FOURCC char A (7 bits) |
| 23   | arity bit 2 |
| 22–16 | FOURCC char B (7 bits) |
| 15   | arity bit 1 |
| 14–8  | FOURCC char C (7 bits) |
| 7    | arity bit 0 |
| 6–0  | FOURCC char D (7 bits) |

This means a single 32-bit word carries both the message type and its argument count, keeping the protocol framing self-contained.

## API

### Macros

| Macro | Description |
|-------|-------------|
| `MULTICORE_FIFO_FOURCC(a, b, c, d)` | Builds a bare FOURCC word from four characters |
| `MULTICORE_FIFO_FOURCC_FROM_WORD(word)` | Strips arity bits to recover the bare FOURCC |
| `MULTICORE_FIFO_WORD_FROM_ARITY(arity)` | Encodes arity into the high-bit positions |
| `MULTICORE_FIFO_ARITY_FROM_WORD(word)` | Decodes arity from a functor word |

### Functions

```c
// Push a functor with no payload (or declare arity without pushing args yet)
void multicore_fifo_push_fourcc_blocking(uint32_t fourcc, size_t arity);

// Push functor + all payload words atomically (interrupts disabled during push)
void multicore_fifo_push_fourcc_args_blocking(uint32_t fourcc, size_t arity, const uint32_t *args);

// Convenience: push functor + exactly one payload word
void multicore_fifo_push_fourcc_arg_blocking(uint32_t fourcc, uint32_t arg);

// Pop one FIFO word into the decoder; returns 0 when message is complete
int multicore_fifo_pop_fourcc_blocking(struct multicore_fifo_fourcc *fourcc);

// Feed a word into the decoder without blocking (use when word is already in hand)
int multicore_fifo_fill_fourcc(struct multicore_fifo_fourcc *fourcc, uint32_t word);
```

### Decoder struct

```c
struct multicore_fifo_fourcc {
    size_t   arity;       // decoder state (words received so far)
    uint32_t words[16];   // words[0] = functor; words[1..arity] = payload
};
```

Accessor inlines:

```c
uint32_t        multicore_fifo_fourcc_peek(const struct multicore_fifo_fourcc *);  // bare FOURCC
size_t          multicore_fifo_fourcc_arity(const struct multicore_fifo_fourcc *); // payload count
const uint32_t *multicore_fifo_fourcc_args(const struct multicore_fifo_fourcc *);  // payload pointer
```

## Demo (`main.c`)

Core 0 sets up an IRQ handler on `SIO_FIFO_IRQ_NUM(0)` and dispatches incoming messages by FOURCC:

| FOURCC | Arity | Meaning |
|--------|-------|---------|
| `COR1` | 0 | Core 1 has started |
| `TICK` | 1 | Core 1 timestamp (µs) |
| `DEAD` | 0 | Core 1 finished; core 0 resets and relaunches it |

Core 1 sends those three message types, waits 1 s between ticks, then terminates. Core 0 automatically restarts it on `DEAD`.

Sample UART output:

```
Received FOURCC by core 0: COR1 with arity 0 and args:
Core 1 has started.
Received FOURCC by core 0: TICK with arity 1 and args: 0x000f4240
Core 1 ticked at 1000000 microseconds.
...
Received FOURCC by core 0: DEAD with arity 0 and args:
Core 1 is dead.
```

## Building

Requires the [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk) (v2.2.0) and the ARM toolchain (`14_2_Rel1`). The project targets the **Pico 2** (`pico2` board) by default.

```bash
mkdir build && cd build
cmake ..
ninja
```

Flash `multicore_fifo_fourcc.uf2` to the board, then connect a serial terminal at 115200 baud to the UART pins.

## License

MIT — Copyright 2026, Roy Ratcliffe, Northumberland, United Kingdom.
