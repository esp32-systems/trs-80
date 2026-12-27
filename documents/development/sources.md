# Sources

**No code was copied from any source in the first table** : they were read for facts, or run to compare with.

| Source | What was taken from it |
| --- | --- |
| Tandy's Model 4 Technical Reference Manual (1985) | Ports, maps, the picture, timing |
| <https://trs-80.com/main-internal-ports-and-i-o.htm> | The Model I's and III's ports |
| <https://www.classiccmp.org/cpmarchives/trs80/mirrors/www.discover-net.net/~dmkeil/trs80/trstech.htm> | JV1, JV3 and DMK files, and ports |
| The notes of `trs80-cassette`, by Lawrence Kesteloot | How tapes are written |
| The ROMs | What they expect. Parts were disassembled |
| MAME 0.289 | It was run, to compare a picture, and to load two tapes |

The graphics board's ports are from general knowledge, as the manual that was read hasn't got them.

What the ROMs are is in `../roms.md`. They are not free to publish, and aren't in the repository.

## Code from the owner's other projects

| | From | |
| --- | --- | --- |
| `common` `display` `usb` `hid` `keyboard` `sound` `storage` `roms` `network`, `control.py` | `/aux/systems/components` | As it is |
| `runtime`, `environment` | `genesis`, and `file.c` from `neo6502` | Names changed |
| `z80`, `control`, the menu, settings and `testdisplay` | `sam-coupe` | The commands and items are the TRS-80's |
| `wd1793` | `dragon-beta` | The WD1771, and a drive with no disk in it |

`trs80` is new, but for its queues for sound and drawing, and `trs80_run.c`, which are from `sam-coupe`.

## Code by others

| | |
| --- | --- |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | The font, from the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF, esp_codec_dev | Downloaded when building |

**The licence is MIT** (`LICENSE`), with the parts by others in `NOTICE`.
