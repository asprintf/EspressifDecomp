# Third-party code

Code in the ESP32-H2 ROM that Espressif took from other projects. It was changed where needed to match the ROM byte for
byte. Each file starts with the notices of its authors, and those licences apply to it, not the Apache License of the
rest of this repository.

| Files | Project | Authors | Licence |
|---|---|---|---|
| `newlib_*` | [newlib](https://sourceware.org/newlib/), from [Espressif's fork](https://github.com/espressif/newlib-esp32) | Red Hat, the Regents of the University of California, SiFive, Arm, Todd C. Miller, Ted Unangst and others | BSD and similar, public domain (`explicit_bzero`); see each file and [COPYING.NEWLIB](COPYING.NEWLIB) |
| `heap_tlsf*` | TLSF memory allocator 3.1, from ESP-IDF v4.4 | Matthew Conte; changes by Espressif | BSD 3-Clause |
| `heap_tlsf_hooks.h` | Hooks the ROM adds to TLSF | Espressif, EspressifDecomp contributors | Apache 2.0 |
| `md5.c` | MD5, from ESP-IDF | Colin Plumb, Jouni Malinen | Public domain and BSD 3-Clause |
| `miniz.c` | miniz 1.14 | Rich Geldreich | Public domain (Unlicense) |

`COPYING.NEWLIB` is newlib's own, unchanged list of licences. It also covers parts of newlib that are not used here.

The ROM also contains parts of GCC's libgcc (GPL 3 with the GCC Runtime Library Exception) and a few more newlib
objects. Their source is not in this repository: `make sha256` takes them from the toolchain, as listed in
`decomp/lib_objects.tsv`.
