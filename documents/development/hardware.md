# The hardware

From the ROM's listing, the manual, MAME's source and what programs do.

- A Z80 at 3.25MHz. A line is 208 T-states and a picture 312 lines, so 50.08 a second.
- The picture is 256 x 192. The interrupt is at its end, for 8 lines.

## Memory

| | |
| --- | --- |
| `0000` | The ROM, 8K |
| `2000` | The picture, 32 x 24 characters. Bit 7 is inverse |
| `2400` | The same. Here the Z80 waits while the picture is drawn, and at `2000` it doesn't |
| `2800` | The shapes of 128 characters, 8 bytes each. They can't be read |
| `2C00` | The same, with waits |
| `3000` | 1K of RAM, four times |
| `4000` | What is added : 16K, 32K or 48K |

## Ports

| | |
| --- | --- |
| Even, read | The keyboard : A8 to A15 low choose rows, bits 0 to 4 are keys, 0 if down. Bit 5 is the tape. The speaker goes in |
| Even, written | Bit 3 is the tape, and the speaker goes out |
| `01`, read | Boldfield's joystick : bit 0 up, 1 down, 2 right, 3 left, 5 fire. 1 if pressed |
| `DD` `DF` | Lex van Sonderen's AY-3-8910 : its register, and its data. It has 1.625MHz. Its port A is a joystick |
| `FD` `FF` | Another board's AY-3-8910 |

**ETI's colour board** keeps a colour for each character : that which was last written to `2700`, when the character was. Bits 4 to 6 are the ink and 0 to 2 the paper (blue, red, green).

## Tapes

A file is a header of 25 bytes and then its data, each with a check, which is all the bytes exclusive-ored.

| | |
| --- | --- |
| `00` | 0 words, 32 bytes |
| `01` | The name, 10 characters |
| `0B` `0D` | The size, and the address |

In a `.tap` each has its size before it. On a tape there is also a first byte, 0 for a header and FF for data. A leader is 8192 waves of 2011 T-states (1024 for data), then 600 and 790, then two of 798 for a 0 and of 1588 for a 1.

A `.ace` is memory from `2000`, packed, with the registers in it : `ace_snapshot.c`.
