@echo off
rem Builds Kralle for Windows x64. See BUILD.md.
rem   Build.cmd            Kralle.exe into build\play
rem   Build.cmd engines    Stockfish.exe and Fairy.exe into build\play
rem   Build.cmd test       the self-test build, build\Kralle-tests.exe
rem   Build.cmd to DIR     Kralle.exe into DIR
setlocal
cd /d "%~dp0"
set TC=%CD%\toolchain\llvm-mingw-20261202-ucrt-x86_64\bin
if not exist "%TC%\clang++.exe" (
  echo Toolchain not found. Extract llvm-mingw-20261202-ucrt-x86_64 into the toolchain folder. See BUILD.md.
  exit /b 1
)
if not exist build\play mkdir build\play
set TEMP=%CD%\build
set TMP=%TEMP%
if "%1"=="engines" goto engines
set OUT=Kralle.exe
set FLAGS=
set DEST=build/play
if "%1"=="to" set DEST=%~2
if "%1"=="test" set OUT=Kralle-tests.exe
if "%1"=="test" set FLAGS=-DPROBE_BUILD
if "%1"=="test" set DEST=build
if not exist build\tal mkdir build\tal
if exist build\tal\nnue.o goto link
pushd build\tal
"%TC%\clang++.exe" -O3 -std=c++17 -DNDEBUG -include xmmintrin.h -c ..\..\third_party\tal\src\engine\board.cpp ..\..\third_party\tal\src\engine\book.cpp ..\..\third_party\tal\src\engine\egdb_index.cpp ..\..\third_party\tal\src\engine\egdb_probe.cpp ..\..\third_party\tal\src\engine\eval.cpp ..\..\third_party\tal\src\engine\inflate.cpp ..\..\third_party\tal\src\engine\nnue.cpp ..\..\third_party\tal\src\engine\search.cpp || exit /b 1
popd
:link
"%TC%\windres.exe" -i src\Kralle.rc -o build\Kralle-icon.o -O coff || exit /b 1
"%TC%\clang++.exe" -std=c++17 -O2 -static -s -DNDEBUG -Ithird_party/tal/src/engine src/main.cpp build/Kralle-icon.o -Wl,--no-insert-timestamp -Wl,--dependent-load-flag=0x800 -mguard=cf build/tal/*.o -o %DEST%/%OUT% %FLAGS% -municode -mwindows -lgdiplus -lcomdlg32 -lshell32 -lgdi32 -lwinmm -lcomctl32 -lws2_32 -lsecur32 -lcrypt32 -lncrypt -lbcrypt -liphlpapi -ldnsapi -lpthread -Wl,--stack,8388608
exit /b %errorlevel%
:engines
set CC="%TC%\clang++.exe"
set SOURCE_DATE_EPOCH=1796083200
set FLAGS=-Wl,--no-insert-timestamp -std=c++14 -O2 -DNDEBUG -DIS_64BIT -static -s -Wl,--gc-sections -ffunction-sections -fdata-sections -Wno-deprecated-declarations
if exist build\engines rmdir /s /q build\engines
mkdir build\engines
%SystemRoot%\System32\tar.exe -xf engines\Stockfish-sf_11.zip -C build\engines || exit /b 1
%SystemRoot%\System32\tar.exe -xf engines\Fairy-Stockfish-fairy_sf_14.zip -C build\engines || exit /b 1
pushd build\engines\Stockfish-sf_11\src
%CC% %FLAGS% benchmark.cpp bitbase.cpp bitboard.cpp endgame.cpp evaluate.cpp main.cpp material.cpp misc.cpp movegen.cpp movepick.cpp pawns.cpp position.cpp psqt.cpp search.cpp thread.cpp timeman.cpp tt.cpp uci.cpp ucioption.cpp syzygy\tbprobe.cpp -lpthread -o ..\..\..\play\Stockfish.exe || exit /b 1
popd
rem Kralle's one change to Fairy-Stockfish: src\uci.cpp adds the "validate" and "state" commands.
copy /y src\uci.cpp build\engines\Fairy-Stockfish-fairy_sf_14\src\uci.cpp >nul
pushd build\engines\Fairy-Stockfish-fairy_sf_14\src
%CC% %FLAGS% -std=c++17 -include iterator -DLARGEBOARDS -DPRECOMPUTED_MAGICS -DNNUE_EMBEDDING_OFF benchmark.cpp bitbase.cpp bitboard.cpp endgame.cpp evaluate.cpp main.cpp material.cpp misc.cpp movegen.cpp movepick.cpp parser.cpp partner.cpp pawns.cpp piece.cpp position.cpp psqt.cpp search.cpp thread.cpp timeman.cpp tt.cpp tune.cpp uci.cpp ucioption.cpp variant.cpp xboard.cpp nnue\evaluate_nnue.cpp nnue\features\half_ka_v2.cpp nnue\features\half_ka_v2_variants.cpp syzygy\tbprobe.cpp -lpthread -o ..\..\..\play\Fairy.exe || exit /b 1
popd
