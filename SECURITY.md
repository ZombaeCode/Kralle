# Security

## Reporting a vulnerability

Please report security problems privately through this repository's **Security** tab, using **Report a vulnerability**. Do not open a public issue for a vulnerability, and do not include personal information you do not need to share. Kralle is a volunteer project: there is no bug bounty and no guaranteed response time, but reports are welcome and will be read.

Supported version: the latest release only.

## What Kralle does

- **No network use by default.** Single-player, Local Two Players, lessons and tournaments run on one computer and open no network connections. Kralle has no account, telemetry, update check or cloud service.
- **Kralle Link** (multiplayer over a private network) connects only when you choose Host or Join. Connections use TLS with the host's key pinned through the invitation, short-lived invitation codes and bounded message handling. Participants can see each other's network addresses.
- **Nearby discovery** is optional and off by default. When it is on, Kralle announces a random session label and port through Windows DNS-SD; the Windows mDNS responder may also publish the computer's host name on the local network.
- **Files.** Saved games, sessions, tournaments and recovery files are read with size limits and validation, and damaged files are refused without losing the current game.
- **Engines.** Stockfish and Fairy-Stockfish run as local child processes connected through pipes. Checkers System Tal runs inside Kralle.

## Known limitations

- The executables are **not code-signed**. Windows SmartScreen may warn on first launch. Check the SHA-256 hash against the published `SHA256SUMS`, and only download Kralle from the GitHub releases page or gracevel.com.
- There has been **no independent security audit**. Testing covered adversarial input on the local loopback interface, damaged files and malformed network messages, not a real network or hostile hardware.
- Kralle Link is intended for trusted private networks. Do not expose a Kralle host to the internet.

No software can be guaranteed free of vulnerabilities. Kralle is provided without warranty; see [LICENSE](LICENSE).
