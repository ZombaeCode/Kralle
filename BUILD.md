# Building Kralle

Kralle builds on Windows x64 with one free toolchain and no other dependencies. These steps rebuild `Kralle.exe`, `Stockfish.exe`, `Fairy.exe` and the release package `Kralle.zip`.

## 1. Get the toolchain

Download **llvm-mingw 20261202, UCRT, x86_64** from the releases of <https://github.com/mstorsjo/llvm-mingw> (`llvm-mingw-20261202-ucrt-x86_64.zip`). The archive used for the release had this SHA-256 and size; if the downloaded file differs, the binaries may not match:

```
89853CEEAE5863C9E69B13576D0DA910B586AFF5B250A3A4C2951CD71B497158  190,692,164 bytes
```

Extract it so that this file exists:

```
toolchain\llvm-mingw-20261202-ucrt-x86_64\bin\clang++.exe
```

For example, from the repository folder in PowerShell:

```powershell
New-Item -ItemType Directory -Force toolchain
tar.exe -xf $HOME\Downloads\llvm-mingw-20261202-ucrt-x86_64.zip -C toolchain
```

The `toolchain` and `build` folders are ignored by Git.

## 2. Build

From the repository folder:

```powershell
cmd /c Build.cmd            # Kralle.exe into build\play
cmd /c Build.cmd engines    # Stockfish.exe and Fairy.exe into build\play
powershell -NoProfile -ExecutionPolicy Bypass -File .\Package.ps1   # build\Kralle.zip
```

- `Build.cmd` compiles Checkers System Tal once into `build\tal`, then compiles and links `src\main.cpp` with the icon resource. Delete `build\tal` after changing Tal.
- `Build.cmd engines` extracts the two upstream archives from `engines\` into `build\engines`, copies Kralle's modified `src\uci.cpp` into Fairy-Stockfish, and compiles both engines with `SOURCE_DATE_EPOCH=1796083200`.
- `Package.ps1` writes `build\Kralle.zip` with `Launch-Kralle.cmd`, the three executables, Tal's data, the portrait and dialogue, and all licence notices.
- `Build.cmd test` builds the self-test executable `build\Kralle-tests.exe` (`-DPROBE_BUILD`). Run it from a folder that also holds the files of `build\play`, with `--test` for the core rule checks or `--exercise` for the full interface suite. The suites open windows and take several minutes.

## 3. Check the result

```powershell
Get-FileHash build\play\*.exe, build\Kralle.zip
```

The release was built this way. Expected SHA-256:

| File | SHA-256 |
| --- | --- |
| `Kralle.exe` | `5FF2313771BA0CF2FBD352E94FD52002554B5AD9D886803A464087B2E27D4777` |
| `Stockfish.exe` | `2ADC7D9F5527CD60CE28DBA2D7834C26D88B8D5540D7D2EA5BFA8C197B9D41BE` |
| `Fairy.exe` | `9080F2456B7DF7531946C0574EE4D648A036F02B93C735A278D0E56BF3C63179` |
| `Kralle.zip` | see `SHA256SUMS` on the release |

The executables are byte-for-byte reproducible with the toolchain above: the build sets no timestamps, strips symbols and records no paths. The ZIP is identical when built with Windows PowerShell 5.1; other .NET versions may compress differently, in which case compare the extracted files instead.

## Layout

| Path | Contents |
| --- | --- |
| `src/` | Kralle source. `main.cpp` includes the other files; `exercise.h`, `generate.h` and `probe.h` are used only by the self-test build. `uci.cpp` is the modified Fairy-Stockfish file. |
| `assets/` | Portrait, dialogue and translations, loaded at run time |
| `engines/` | Unmodified upstream Stockfish 11 and Fairy-Stockfish 14 source archives |
| `third_party/tal/` | Checkers System Tal source, data and notices |
| `licenses/` | Licence texts and notices copied into the package |
