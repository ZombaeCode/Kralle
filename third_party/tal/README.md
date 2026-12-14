# Checkers System Tal

An English draughts (American checkers) engine for Windows PCs, by Chris
Whittington. It plays in CheckerBoard, Martin Fierz's free Windows program for checkers
engines, and on the command line.

Website: [whittingtonchess.com/checkers-system-tal.html](https://whittingtonchess.com/checkers-system-tal.html)

- **Search:** alpha-beta (PVS) with iterative deepening, transposition
  table, late-move reductions, ProbCut, reverse futility pruning and
  razoring; multi-threaded (lazy SMP).
- **Evaluation:** a small neural network (NNUE) - 128 values a side built up
  incrementally, two small hidden layers, plus the exact arrangement of every
  2x2 block of squares; about 0.6 MB, trained on its own games.
- **Endgame tables:** its own, with exact distances to the win. The 4- and
  5-piece tables ship with it (8 MB); the 6-piece set (777 MB) can be built
  in about two hours on a laptop (below).
- **Opening book:** 425,000 positions covering every 3-move ballot to ply 20,
  each move searched "warm" - the way a game move is made, with the work on
  the moves before it still in memory. That was worth about 6 Elo at one
  second a move over the same book built conventionally.

It began on 6 October 2026 as a fork of the engine of
[Retro Checkers](https://github.com/Chris-Whittington-Chess/Retro-Checkers-esp32),
the author's hand-held checkers game for small ESP32 boards, and was then
grown for the PC.

## Results

Matches in October 2026. Our engine with its 6-piece tables, the opponents
with theirs; one thread each. Elo difference, + meaning Checkers System Tal
ahead, with the 95% interval.

**100 ms a move**, from positions eight plies into the game:

| Opponent | Result |
|---|---|
| Cake 1.85 | +129 +- 9 |
| KingsRow 1.20 (its default book) | +17 +- 5 |
| KingsRow 1.20 (its best-moves book) | -3 +- 4 |
| GuiNN Checkers 2.06 | +14 +- 5 |
| Cake 1.89f | +4 +- 4 |

**One second a move**, against Cake 1.89f, the strongest of them:

| Start | Result |
|---|---|
| Positions eight plies in | about level |
| The 3-move ballots, both engines with their books | -5.5 +- 3.7 |

The remaining gap on the ballots is Cake's opening book; with both books off
the two engines are level there. Margins between all these engines shrink as
the time per move grows - more games are drawn - so the fast figures flatter
everybody's stronger side.

## Download and install in CheckerBoard

The [release](https://github.com/Chris-Whittington-Chess/Checkers-System-Tal/releases)
holds a zip with the engine ready built (Windows, 64-bit, a CPU with AVX2 -
any Intel or AMD processor from about 2015 on).

1. Close CheckerBoard.
2. Unzip, and copy `cstal64.dll` **and** the folder `cstal` into
   CheckerBoard's `engines` folder.
3. Start CheckerBoard: **Engine > Select**, choose `cstal64.dll`.

Its thinking shows on CheckerBoard's status line, starting "CST". Settings
are typed into **Engine > Engine command**:

| Command | Meaning | Default |
|---|---|---|
| `set hashsize N` | hash table, MB | 256 |
| `set book 0` / `1` | opening book off / on | 1 |
| `set threads N` | search threads | 1 |
| `set enable_wld 0` / `1` | endgame tables in the search | 1 |

To use 6-piece tables, build them (below) and put `egdb6d.bin` in
`engines\cstal\data\`; they are used automatically. More detail in
[docs/CHECKERBOARD.md](docs/CHECKERBOARD.md).

## Build from source

With Visual Studio 2026 (C++ desktop workload, which includes clang-cl):

    build-host.cmd     bin\rcheck.exe (the engine), bin\egdb_build.exe, bin\cbhost.exe
    build-cb.cmd       bin\cb\cstal64.dll and bin\cb\cstal\ (the CheckerBoard engine)

`set RC_FLAGS=/arch:SSE2` before `build-host.cmd` builds for CPUs without
AVX2. If Visual Studio is installed elsewhere, edit the `vcvars64.bat` path
at the top of the two scripts.

`bin\rcheck.exe perft 9` checks move generation; `bin\rcheck.exe engine`
starts the text protocol the match tools and the CheckerBoard DLL use (see
the comment at the top of `host/main.cpp`).

**6-piece tables** (about 2 hours on a laptop, and about 9 GB of free disk while building; the folder `egdb-data6` can be deleted afterwards):

    bin\egdb_build.exe 6 egdb-data6
    bin\egdb_build.exe prep 6 6 egdb-data6
    python tools\egdb_pack.py egdb-data6 data\egdb6d.bin

## What is here

- `src/engine/` - board (32-square bitboards), search, NNUE, endgame table
  probe, opening book.
- `host/` - `rcheck` (engine protocol, perft, self-play, labelling, tests),
  `egdb_build` (the table builder), `cbengine` (the CheckerBoard DLL),
  `cbhost` (runs a CheckerBoard engine DLL in our protocol, for matches).
- `data/` - the net, the opening book, the 4- and 5-piece tables.
- `tools/` - matches and statistics (`match.py`, `gauntlet.py`), the book
  builder (`book_ballot.py`), net training (`tools/nnue/`), profiling.
  Python 3; training needs PyTorch.
- `openings/` - the 3-move ballots and 8-ply opening sets used for testing.
- `docs/` - [how a checkers engine plays, and how far the middle has
  shrunk](docs/CHECKERS-ENGINES.md) (an essay, with the measurements behind
  it); [the net experiments](docs/NET-DEEP-DIVE.md); the
  [pattern inputs](docs/PATTERN-INPUTS.md); the
  [CheckerBoard engine](docs/CHECKERBOARD.md).

The engines it was measured against - Cake by Martin Fierz, KingsRow by Ed
Gilbert, GuiNN Checkers - are their authors' work, used only as opponents;
none of their code, books or tables is part of this project.

## Licence

Apache License 2.0 - see [LICENSE](LICENSE), [NOTICE](NOTICE) and
[THIRD-PARTY-NOTICES](THIRD-PARTY-NOTICES).
