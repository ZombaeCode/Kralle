# Kralle

**Kralle by GraceVel** is a free, offline-first program for learning and playing chess, American checkers (English draughts) and Japanese shogi on Windows. It includes lessons, puzzles and practice, a board editor and game analysis, Local Two Players, matches across a private network, and tournaments with human and computer players.

Website: [gracevel.com/kralle](https://gracevel.com/kralle)

## Download

Download `Kralle.zip` from the [Releases](../../releases) page or from [gracevel.com/download](https://gracevel.com/download). Extract the whole archive, then run `Launch-Kralle.cmd` (or `play\Kralle.exe`). There is no installer. Everything needed for all three games is in the one package, and single-player and Local Two Players work without a network connection.

Before opening a download, compare its SHA-256 hash with the published `SHA256SUMS`:

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath .\Kralle.zip
```

A matching hash shows that the file is the one published. It cannot show who published it. Kralle is not code-signed, so Windows SmartScreen may warn before the first launch.

## System requirements

- Windows 10 or Windows 11, 64-bit (x64). Testing used Windows 11. Windows 10 and ARM devices have not been tested.
- CPU only; no graphics card features are required. The design target is a computer with 4 GB of RAM.
- About 7.2 MB of disk space when extracted.
- A keyboard and mouse. Game controllers are supported but were not tested with physical hardware.

## Features

- **Three games.** Chess with Stockfish 11, American checkers with Checkers System Tal, and shogi with a modified Fairy-Stockfish 14. All engines run on your computer.
- **Learning.** Lessons, learning paths, puzzles and practice exercises, analysis of finished games, and printable game records.
- **Ways to play.** Against the computer at five difficulty levels, Local Two Players on one computer, or Kralle Link across a private network with spectator displays.
- **Tournaments.** Knockout, Blood Rounds (double elimination), Gauntlet (round robin) and Duals (teams), for any of the three games. Matches can be played on the organizing computer, over Kralle Link or entered by hand, and computer players can take part.
- **Languages.** 13 interface languages. The translations were machine-written and have not had native-speaker review.

The difficulty levels are graded by measured agreement with the engine at full strength. They are not calibrated ratings, and Kralle makes no Elo claims.

## Privacy

Kralle has no account, telemetry, advertising or cloud save, and it makes no network connections until you host or join a Kralle Link game. Link shares moves, tournament entries and the aliases you choose with the other participants, who can also see your network address. Optional nearby discovery is off by default; when it is on, Windows may announce the computer's network host name on the local network. Details: `play\SOURCE-CODE.txt` in the package.

## Building from source

See [BUILD.md](BUILD.md). The release binaries are reproducible: building this source with the named toolchain gives the same `Kralle.exe`, `Stockfish.exe` and `Fairy.exe` bytes as the release.

## Licence

Kralle's own source code is licensed under the **GNU General Public License version 3 or (at your option) any later version** ([LICENSE](LICENSE)).

Kralle includes or works with third-party software under its own terms: Stockfish and Fairy-Stockfish (GPL-3.0), Checkers System Tal by Chris Whittington (Apache License 2.0) and the LLVM-MinGW toolchain runtime. See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

Kralle's original artwork, insignia (`src/Kralle.ico`), dialogue and translations are also licensed under GPL-3.0-or-later. The Kralle character portrait (`assets/Kralle.png`) is additionally available under the [Creative Commons Attribution-ShareAlike 4.0 International licence](https://creativecommons.org/licenses/by-sa/4.0/) (CC BY-SA 4.0), at your choice. Neither licence grants trademark rights in the GraceVel or Kralle names. See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md#kralle-artwork-dialogue-and-translations).

## No warranty

Kralle is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details. No software can be guaranteed free of defects or vulnerabilities; see [SECURITY.md](SECURITY.md).

---

### A note from the creator

Nobody cares, but I made this project for the things I love.

Kralle is not perfect. It may contain bugs, mistakes in its design, and things I may have overlooked.

I actively support anyone who wants to use, study, modify or improve Kralle for their own work.

If this project helps someone learn something new, create something of their own, or move even a little closer to their goals in life, then making it was worthwhile.

Thank you for giving Kralle a chance.

— GraceVel
