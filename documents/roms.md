# The ROMs

They aren't included, as they are copyright.

**Put them in `/systems/roms/trs-80` on the SD card.** On a PC that is `roms/trs-80`, in the directory that the program is in, or `build/roms/trs-80` if you built it yourself.

Only the files of the model that you use have to be there. The names are those that MAME uses, and its sets `trs80m3` and `trs80l2` have nearly all of them. There is no official place to download them. They can be read from the chips of a machine that you own, with an EPROM reader.

| File | Size | | SHA-256 of the one that was tried |
| --- | --- | --- | --- |
| | | **The Model 4** | |
| `trs80m4.rom` | 14K | Its BASIC, which is the Model III's | `89ab093f1b4234b8265122ecd4f45d7cda5c1a0b26ec929bce32c1756e826133` |
| `8044316a.u36` | 2K | The characters | `ba09f130d24e17dcbbc16290a2f357c731f0d96bf76530f5b80efff84376bb01` |
| | | **The Model III** | |
| `8041364.u104` | 8K | ROM A | `e07657048b17f14aea5fb896064719bceea3b8a16d723e89dba99a3a7c9257ac` |
| `8040332.u105` | 4K | ROM B | `6c83fba3f17e29e91389ec3528c31c8f73ba0c1d407cf857ff49e3b88c445d1a` |
| `8040316c.u106` | 2K | ROM C | `5dc01d433669a66e6e3355f4b2efde5ccea00bde2bcb4df6a5dd86d7e7a8e81a` |
| `8044316a.u36` | 2K | The characters : the same file | |
| | | **The Model I, Level II** | |
| `rom-a.z1` | 4K | At `0000` | `f4249fcdcc52f1ad28fe0f8fb5490138b5a4a8bccdc1333d7b9ac1d09f535d92` |
| `rom-b.z2` | 4K | At `1000` | `4c4fa34b1aae9bc203a37c87d14ff0435f7ae204f183ae8ea4ddb8317d77c14c` |
| `rom-c.z3` | 4K | At `2000` | `30f90c5c043a667123918cce7a909e786bc318df5bf1bf7af22ae531fdaf417e` |
| `mcm6670p.z29` | 1K | The characters. Some have it as `trs80m1.chr` | `6dd67d0fdaf689e92bfe4dd78615a709bce88cb3831427da0e39d062ba9d9a23` |
| | | **The Model I, a later Level II** (it says `MEM SIZE?`) | |
| `rom-a_alt.z1` | 4K | | `528b98cf450105326920090644bcce1ca9c74653a4d458b36c5a138784c0e0f5` |
| `rom-b_alt.z2` | 4K | | `8ba0773af2610943ec50bbbe1dbb17c9a9da1681c838cc2c57a4f702652d9095` |
| `rom-c_alt.z3` | 4K | With `mcm6670p.z29` too | `e6de98d3b0ad7ffd3236944574d152005751f6931aa4314cf18f0026812c6a69` |
| | | **The Model I, Level I** | |
| `level1.rom` | 4K | With `mcm6670p.z29` too | `74040b583672571038c8239695148194b073333cc7808c952cfecf2a78a20f8c` |

## Disks

There are none with it. LDOS (for the Model I and III) and LS-DOS (for the 4) are given away with their owner's permission, at <https://www.tim-mann.org/misosys.html>, which says how. They were tried here : LDOS 5.3.1 on the Models I and III, and LS-DOS 6.3.1 on the 4 (`validation.md`). TRSDOS is still Tandy's.
