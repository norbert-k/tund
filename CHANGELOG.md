# Changelog

## 3.2

### Added

- Tray icon that shows how many friends are online, with on, off and log.
- Log page in the app.
- Windows installer, with a Start menu entry and a normal uninstaller.
- Only one copy of the app opens at a time.

### Fixed

- Recompia did not list TunD, because the Windows network card had "VPN" in its name.

## 3.1

### Added

- Auto mode: start TunD without arguments to play LAN games with every PC on your Tailscale network.

- Background service for Windows, Linux and macOS that starts with the computer: `tund-cli install`.
- Steam Deck: TunD stays installed when SteamOS updates.
- New desktop app with one screen: set up, on or off, and who is online. Hosting and joining your own server is still possible with `tund-cli`.
- macOS: programs that shout to `255.255.255.255` or multicast work too.
- Games that assume a small network and shout to `10.64.x.255` find each other too.
- TunD reconnects by itself when Tailscale disconnects or changes its address.
- Auto mode asks for administrator rights itself on Linux and macOS.
- Releases are built for `tailscale-v*` tags.

### Fixed

- Relay `255.255.255.255`, which many games use to find each other, and send it to TunD on Windows and Linux.
- Relay IPv4 multicast to every peer.
- Stop unreachable peers from causing receive errors on Windows.
- Drop Tailscale discovery messages so Tailscale cannot route itself through TunD.
- Lower the TUN MTU from 1400 to 1190 so datagrams fit inside Tailscale without fragmentation.

## 3.0 - 2026-08-14

TunD 3.0 uses protocol version 5 and is not compatible with the 2.x series. Upgrade the server
and every client together.

### Added

- Paginated peer-list snapshots that cover all 253 client addresses.
- Authenticated peer-list retries when UDP pages are lost.
- Automatic client reconnection with capped exponential backoff and TUN recreation.
- Random process session IDs that isolate replay windows across restarts.

### Changed

- The authenticated datagram header now includes a 64-bit sender session ID.
- Client reconnects clear stale peer state and accept a newly assigned virtual IP.
