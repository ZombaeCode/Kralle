# Licences and third-party notices

Kralle combines GraceVel's own code with separately licensed components. Each keeps its own licence. Nothing here relicenses third-party material.

| Component | Where | Licence | Changes |
| --- | --- | --- | --- |
| Kralle application code and insignia | `src/` (except `src/uci.cpp`; includes the insignia `src/Kralle.ico`), `Build.cmd`, `Package.ps1`, `Launch-Kralle.cmd` | GPL-3.0-or-later, [LICENSE](LICENSE) | Original work |
| Stockfish 11 | `engines/Stockfish-sf_11.zip`, built as `Stockfish.exe` | GPL-3.0, upstream grant of version 3 or any later version | None |
| Fairy-Stockfish 14 | `engines/Fairy-Stockfish-fairy_sf_14.zip` and `src/uci.cpp`, built as `Fairy.exe` | GPL-3.0, upstream grant of version 3 or any later version | `src/uci.cpp` replaces upstream `src/uci.cpp` |
| Checkers System Tal | `third_party/tal/`, compiled into `Kralle.exe`; `nnue.bin` and `egdb.bin` ship beside it | Apache License 2.0 | None to the engine source or data |
| LLVM-MinGW 20261202 runtime | Statically linked into all three executables | Apache 2.0 with LLVM Exceptions; MinGW-w64 runtime; winpthreads | None |
| Kralle artwork, dialogue and translations | `assets/` | GPL-3.0-or-later; the portrait also CC BY-SA 4.0 | Original work |

## Stockfish 11

Tag `sf_11`, commit `c3483fa9a7d7c0ffa9fcc32b467ca844cfb63790`, from <https://github.com/official-stockfish/Stockfish>. Copyright the Stockfish developers; authors are listed in [licenses/Stockfish-AUTHORS.txt](licenses/Stockfish-AUTHORS.txt). Licence: [licenses/GPL-3.txt](licenses/GPL-3.txt). The archive in `engines/` is the unmodified upstream source.

## Fairy-Stockfish 14

Tag `fairy_sf_14`, commit `f3e6969d11d1bec17eba26e7ae0e629ad4af71dd`, from <https://github.com/fairy-stockfish/Fairy-Stockfish>. Copyright the Fairy-Stockfish and Stockfish developers; authors are listed in [licenses/Fairy-AUTHORS.txt](licenses/Fairy-AUTHORS.txt). Licence: [licenses/GPL-3.txt](licenses/GPL-3.txt).

**Modified for Kralle, December 2026.** `src/uci.cpp` adds the `validate` and `state` commands that Kralle uses to check shogi and chess positions, and reports a legal intended chess draw claim. The build switches off the embedded network (`-DNNUE_EMBEDDING_OFF`). The upstream archive in `engines/` is unmodified; `Build.cmd engines` copies `src/uci.cpp` over the upstream file before compiling.

## Checkers System Tal

Copyright 2026 Chris Whittington, <https://whittingtonchess.com/checkers-system-tal.html>. Licensed under the Apache License 2.0. The files [third_party/tal/LICENSE](third_party/tal/LICENSE), [third_party/tal/NOTICE](third_party/tal/NOTICE) and [third_party/tal/THIRD-PARTY-NOTICES](third_party/tal/THIRD-PARTY-NOTICES) are reproduced unchanged and ship in the package as `Tal-LICENSE.txt`, `Tal-NOTICE.txt` and `Tal-THIRD-PARTY-NOTICES.txt`.

Kralle uses revision `8836208af608d17f51e35730c4396d8771a39c7f`: the engine source (`src/engine/`), the command-line host (`host/main.cpp`, for reference; Kralle does not build it), the NNUE network `data/nnue.bin` and the 4-piece endgame database `data/egdb.bin`. The opening book and the 5-piece database are not included. Kralle calls the engine through its own interface in `src/core.h`; the Tal files are unchanged.

The NOTICE reads, in part: *"This product was created by Chris Whittington. It includes a checkers (English draughts) engine, an NNUE evaluation network (data/nnue.bin), endgame databases … all computed or trained by Chris Whittington with this engine."* Its inflate decoder follows Mark Adler's puff.c (zlib licence), as set out in its THIRD-PARTY-NOTICES.

## Compiler runtime

All three executables are statically linked with the runtime of llvm-mingw 20261202 (UCRT, x86_64), <https://github.com/mstorsjo/llvm-mingw>. Notices: [licenses/LLVM-MinGW-LICENSE.txt](licenses/LLVM-MinGW-LICENSE.txt), [licenses/MinGW-w64-runtime-LICENSE.txt](licenses/MinGW-w64-runtime-LICENSE.txt), [licenses/winpthreads-LICENSE.txt](licenses/winpthreads-LICENSE.txt). Windows itself supplies the system libraries (GDI+, Winsock, Schannel, the Universal C Runtime) and fonts; none are distributed.

## Kralle artwork, dialogue and translations

Copyright © 2026 GraceVel. The Kralle character portrait (`assets/Kralle.png`), the insignia (`src/Kralle.ico`), the character's dialogue (`assets/Kralle-dialogue.txt`) and its translations (`assets/Translations.txt`) are licensed under the GNU General Public License version 3 or (at your option) any later version, like the rest of Kralle. The translations were machine-written from the original dialogue.

The Kralle character portrait is dual-licensed: you may instead use it under the Creative Commons Attribution-ShareAlike 4.0 International licence, <https://creativecommons.org/licenses/by-sa/4.0/>. Suggested attribution: *"Kralle" character portrait © 2026 GraceVel, CC BY-SA 4.0.*

## Names

GraceVel and Kralle are the project's names. The licences above cover copyright in the code, artwork and text; they grant no trademark rights in these names. A modified version should not suggest that it is made or endorsed by GraceVel.

## Typefaces and system components

Kralle draws its interface with fonts already installed on Windows (Segoe UI, Georgia and their fallbacks). It bundles no fonts, images or sounds from third parties; sounds are synthesised by Kralle's own code.
