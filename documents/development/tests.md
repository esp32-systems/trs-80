# The tests

| | Against | |
| --- | --- | --- |
| `make -C source/shared/parts/wd1793/test test` | Worked out | The disk controller, as a WD1770, WD1771 and WD1793. It needs no ROM, and GitHub runs it |
| `python3 source/tests/machine/run.py [word ...]` | Worked out | The whole machine : BASIC, tapes, disks, memory and the clock, on each model. A few seconds. It needs the ROMs and, for some, `z80asm`. With words, only the tests that have one of them in their names |

The Z80 is tested in `flare-one` and `amstrad-cpc`, not here.

A run that ends by itself, and leaves a picture to look at :

```
build/trs80 -headless -speed 0 -frames 900 -type 'PRINT 6*7\n' -screenshot out.ppm
```
