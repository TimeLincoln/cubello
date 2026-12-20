# What else this package holds

The game is not here: it is made on your computer from your own WAD. These are the programs and parts that make it.

| What | Where | Licence |
|---|---|---|
| The launcher | `Cubello.exe` / `launcher` | GPL-3.0; its look (`menu_look.c`, `menu_font.c`) is from the cvs2-naomi-dc port, AGPL-3.0 |
| SDL 3 | in the launcher and the game | Zlib, https://libsdl.org |
| decomp-toolkit | `kit/bin/dtk` | MIT or Apache-2.0, https://github.com/encounter/decomp-toolkit |
| .NET runtime | in `kit/bin/translator` | MIT, https://github.com/dotnet/runtime |
| Clang, LLD, compiler-rt, libc++ (llvm-mingw) | `kit/cc` | Apache-2.0 with LLVM exceptions (`LLVM.txt`), https://github.com/mstorsjo/llvm-mingw |
| mingw-w64 headers and libraries (Windows) | `kit/cc/sysroot` | Public domain, ZPL and others, https://www.mingw-w64.org |
| GNU C library headers and libraries (Linux) | `kit/cc/sysroot` | LGPL-2.1 or later; from Ubuntu 22.04's `glibc` source package |
| libstdc++ and libgcc (Linux) | `kit/cc` | GPL-3.0 with the GCC Runtime Library Exception; from Ubuntu 22.04's `gcc-12` source package |
| Linux kernel headers (Linux) | `kit/cc/sysroot` | GPL-2.0 with the Linux syscall note |
| OpenSSL 3 (Linux, for the translator's checksums) | `kit/cc/lib` | Apache-2.0 |
| zlib, Zstandard, libpng | `kit/cc/lib`, `kit/files` | Zlib, BSD-3-Clause, libpng-2.0 |

The port's own parts are in `THIRD-PARTY-NOTICES.md`.
