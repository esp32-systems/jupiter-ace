# Sources

| Source | |
| --- | --- |
| The ROM's listing, https://www.jupiter-ace.co.uk/romlisting.html | The ROM, which was assembled from it. Its two halves have the CRCs that MAME gives, `dc8438a5` and `4009f636` |
| The same site | The joystick, the colour board and the sound boards |
| MAME's `ace.cpp` | The times. Facts only : none of it is used |

`hardware.md` has what they said.

## Code from the owner's other projects

Everything but `ace` is from `mz-700`, with small changes, and `ay8910` is from `nabu`. `ace` is new, but `ace_run.c`, `ace_video.c` and `ace_sound.c` started from the MZ's.

## Code by others

| | |
| --- | --- |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | From the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF, esp_codec_dev | Downloaded when building |

**The licence is MIT** (`LICENSE`), with the parts by others, the ROM and Boldfield's software in `NOTICE`.
