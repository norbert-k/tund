<p align="center">
  <img src="logo.svg" width="120" alt="TunD logo">
</p>

<p align="center">
  <a href="https://github.com/norbert-k/tund/releases/latest"><img src="https://img.shields.io/github/v/release/norbert-k/tund" alt="Release"></a>
  <img src="https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20%7C%20Steam%20Deck%20%7C%20macOS-lightgrey" alt="Platform">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-MIT-yellow.svg" alt="License: MIT"></a>
</p>

# TunD

Play LAN games with friends over [Tailscale](https://tailscale.com). TunD runs in the background and makes your PCs look like they are on the same home network, so games find each other.

This is a fork of [danterolle/tund](https://github.com/danterolle/tund) that adds the Tailscale mode, the background service and a new app. The original way of playing, with your own server, still works.

<p align="center">
  <img src="web/assets/gui-preview.png" width="380" alt="The TunD app with two friends online">
</p>

## Table of contents

- [Play LAN games over Tailscale](#play-lan-games-over-tailscale)
- [Project rationale](#project-rationale)
- [How it works](#how-it-works)
- [Without Tailscale](#without-tailscale)
- [Features](#features)
- [Game compatibility](#game-compatibility)
- [Documentation](#documentation)
- [License](#license)

## Play LAN games over Tailscale

Tailscale connects your PCs, but games cannot find each other over it because it carries no broadcast. TunD fixes that. There is no server, key or IP address to set up.

**You need** Tailscale installed and connected on every PC, with all of them on the same tailnet.

### 1. Set up TunD on every PC

| System | Do this |
|---|---|
| Windows | Download and run [TunD-Setup.exe](https://github.com/norbert-k/tund/releases/latest/download/TunD-Setup.exe). That is all. |
| Linux, Steam Deck (Desktop Mode) | Download [tund-linux.tar.gz](https://github.com/norbert-k/tund/releases/latest/download/tund-linux.tar.gz), extract it and open `tund-gui`. |
| macOS | Download [tund-macos.zip](https://github.com/norbert-k/tund/releases/latest/download/tund-macos.zip), extract it, move `TunD.app` to Applications and open it. The first time, allow it in **System Settings → Privacy & Security → Open Anyway**. |

On Linux and macOS, click **Set up TunD** and allow it. The Windows installer does this for you.

From then on TunD runs in the background and starts with the computer. Closing the window leaves an icon in the tray, or in the menu bar on a Mac. From there you can open TunD, turn it off or see the log.

**Steam Deck:** set a password first if you never did, with `passwd` in Konsole. Install Tailscale with [deck-tailscale](https://github.com/tailscale-dev/deck-tailscale). TunD then works in Gaming Mode too, and SteamOS updates keep it.

To update, run the new installer on Windows, or open the new version and click **Update TunD** elsewhere. To remove it, use the menu in the corner.

### 2. Wait for your friends to appear

TunD lists every PC on your tailnet that has it open.

### 3. Play

Open the game's LAN mode. One person hosts and the others join. If the game asks which network to use, choose the address TunD shows you. It is your Tailscale address with `100` replaced by `10`.

### What works

| Game | What to do |
|---|---|
| PC and Steam games with a LAN mode | Nothing. Lobbies show up by themselves. |
| Games that ask for the host's address | Click the copy button next to your friend in TunD. |
| Steam games without a LAN mode | They play through Steam, so you do not need TunD. |
| PC ports and Switch emulators with a LAN mode | If there is a network setting, choose the TunD address. |
| PPSSPP | The host turns on the built-in ad hoc server. The others enter the host's address. |
| Emulators that bridge to a network card (pcap) | Do not work, because TunD is not an Ethernet card. |
| IPX and IPv6 games | Do not work. |

### If something does not work

| Problem | Fix |
|---|---|
| `Waiting for Tailscale` | Open Tailscale and connect it. |
| A friend never appears | Check that they are online in Tailscale and running TunD too. If you changed your Tailscale access rules, allow UDP 9909 between the PCs. |
| The friend appears but the game finds nothing | Allow the game through the firewall on both PCs, for public networks too. Restart the game after starting TunD. |
| `Could not start` | The window says why. It tries again by itself every 10 seconds. |
| Linux: no tray icon | GNOME needs the [AppIndicator extension](https://extensions.gnome.org/extension/615/appindicator-support/). Without it, closing the window ends the app, but TunD keeps running. |
| Linux: nobody can be reached | Turn off the Tailscale exit node. |
| Steam Deck asks for a password you never set | Run `passwd` once in Konsole to set one. |

More details are in the log: menu in the corner, **Show log**. **Copy all** is handy when you ask for help.

Without the app: `tund-cli` runs TunD in a terminal, and `tund-cli install` sets up the background service.

## Project rationale

### Why not use WireGuard/Tailscale/ZeroTier?

Those are better choices for general secure networking, especially when confidentiality or production-grade trust matters.

TunD is deliberately narrower: a small, self-hosted virtual LAN tool with a fixed virtual IPv4 subnet, automatic peer assignment and enough broadcast support for LAN-style games.

A wrapper around another networking tool would still need to build most of that product workflow: simple hosting, peer assignment, routing setup, platform permissions and game-focused guidance around a tool designed for a broader purpose.

Do not use TunD when you need end-to-end confidentiality from the relay server.

### Why C?

The core talks directly to the operating-system interfaces involved:

- UDP sockets
- TUN devices
- platform routing APIs
- Wintun on Windows

C keeps that layer small, explicit and dependency-light. It also made the project useful as a learning exercise rather than just glue around a larger stack.

### AI-assisted development

AI was used as a pair-programming assistant, both in the original project and in this fork. The Tailscale mode, the background service and the app were mostly written that way.

## How it works

```
┌──────────┐         ┌─────────────┐         ┌──────────┐
│ Client A │ ──UDP──▶│  TunD Hub   │◀──UDP── │ Client B │
│ 10.9.0.2 │         │  10.9.0.1   │         │ 10.9.0.3 │
└──────────┘         └─────────────┘         └──────────┘
     ▲                                              ▲
     └──────────── Virtual LAN: 10.9.0.0/24 ────────┘
```

1. One machine runs TunD in **server** mode. On the same physical LAN it only needs to be reachable by the other PCs; over the Internet it needs a reachable UDP port.
2. Other machines connect as **clients**
3. All clients automatically discover each other
4. Traffic is tunneled over UDP through the server
5. Each client gets a virtual IP in the `10.9.0.0/24` range

## Without Tailscale

On the machine that should host the virtual LAN:

```bash
openssl rand -base64 24 > tund.key
chmod 600 tund.key
sudo ./tund-cli server --key-file tund.key
```

On every machine that should join the LAN:

```bash
sudo ./tund-cli client -s <server_ip> --key-stdin
```

Generate a long random key first and use the same key everywhere. Clients can paste or type it when prompted. The CLI still requires administrator/root privileges for TUN setup.

Pre-built binaries are available on the [releases page](https://github.com/norbert-k/tund/releases). See [Usage](docs/USAGE.md) for full instructions.

> **Version compatibility:** TunD 3.0 uses protocol version 5 and cannot connect to 2.x. Upgrade
> the server and every client together.

## Features

- **Zero registration** — no accounts or external service
- **NAT-friendly clients** — clients only need outbound UDP to a reachable server
- **Cross-platform** — Windows/macOS/Linux
- **Desktop app** — sets up the background service and shows who is online, see [`gui/README.md`](gui/README.md)
- **Single CLI binary** — server and client modes in one program
- **IPv4 broadcast support** — useful for LAN-style discovery in compatible games
- **Automatic reconnect** — clients recreate the tunnel after temporary server interruptions
- **Encrypted transport** — datagrams are encrypted in transit; replayed TunD datagrams are rejected

## Game compatibility

TunD transports IPv4 traffic, including broadcast (`10.9.0.255` and `255.255.255.255`) and multicast. It is suitable for direct-IP games and games such as Artemis that use ordinary IPv4 networking.

It is not an Ethernet bridge. Games may need direct IP entry when they require unsupported discovery. Some of those games may not work.

- Layer-2 discovery
- IPv6

Traffic is encrypted in transit between each endpoint and the TunD server. The server still decrypts packets to route them, so TunD is not end-to-end encrypted against the host.

Artemis setup is straightforward. Start the server first. Connect every station with the same key. Use the assigned `10.9.0.x` addresses where the game asks for a host address. Verify first with `ping 10.9.0.1` from each client. If automatic discovery does not appear, prefer entering the host IP manually.

If every machine is already on the same physical LAN and can reach the game host directly, you probably do not need TunD.

## Documentation

- [Usage](docs/USAGE.md)
- [Troubleshooting](docs/TROUBLESHOOTING.md)
- [Technical documentation](docs/TECHNICAL.md)
- [Release checklist](docs/RELEASE.md)
- [Changelog](CHANGELOG.md)
- [App README](gui/README.md)
- [Contributing](CONTRIBUTING.md)
- [Security policy](SECURITY.md)

## License

[MIT](LICENSE)
