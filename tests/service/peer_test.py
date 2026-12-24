"""Plays a friend's PC, to test the TunD service of this computer without Tailscale.

Needs root, 100.64.1.1 and 100.64.1.2 on the loopback card, and a `tailscale` command that lists
both. Run by GitHub Actions on a throwaway machine, see tests/service/macos.sh.
"""

import json
import socket
import struct
import sys
import time

HELLO, HELLO_ACK, DATA = 1, 2, 3
US, FRIEND = "10.64.1.2", "10.64.1.1"
GAME_PORT = 27015


def ask(command):
    try:
        with socket.create_connection(("127.0.0.1", 9910), 2) as service:
            service.sendall(f"tund 1 {command}\n".encode())
            text = b""
            while part := service.recv(65536):
                text += part
        return json.loads(text)
    except (OSError, ValueError):
        return {}


def checksum(data):
    total = sum(struct.unpack(f"!{len(data) // 2}H", data))
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    return ~total & 0xFFFF


def packet(target, text):
    """A UDP packet from the friend's game."""
    source, dest = socket.inet_aton(FRIEND), socket.inet_aton(target)
    header = struct.pack("!BBHHHBBH4s4s", 0x45, 0, 28 + len(text), 1, 0, 64, 17, 0, source, dest)
    header = header[:10] + struct.pack("!H", checksum(header)) + header[12:]
    return header + struct.pack("!HHHH", 5555, GAME_PORT, 8 + len(text), 0) + text


friend = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
friend.bind(("100.64.1.1", 9909))
friend.settimeout(0.2)


def receive(seconds, wanted=None):
    """Answers greetings, and returns the first game packet that contains wanted."""
    end = time.time() + seconds
    while time.time() < end:
        try:
            data, sender = friend.recvfrom(4096)
        except socket.timeout:
            continue
        if data[2] == HELLO:
            friend.sendto(data[:2] + bytes([HELLO_ACK]) + data[3:], sender)
        elif data[2] == DATA and wanted and wanted in data:
            return data[4:]
    return None


failures = 0


def check(name, ok, detail=""):
    global failures
    failures += not ok
    print(f"::{'notice' if ok else 'error'}::{name}: {'works' if ok else 'FAILED'} {detail}")


for _ in range(20):
    receive(2)
    state = ask("status")
    if state.get("friends"):
        break
check("friend joins", bool(state.get("friends")), json.dumps(state))
if not state.get("friends"):
    print("::error::log: " + " | ".join(ask("log").get("log", [])[-12:]))
    sys.exit(1)

game = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
game.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
game.bind(("", GAME_PORT))
game.settimeout(3)

time.sleep(1)
for target in ("10.127.255.255", "255.255.255.255", "10.64.1.255", "239.255.42.99"):
    text = f"anyone at {target}?".encode()
    try:
        game.sendto(text, (target, 5555))
    except OSError as error:
        check(f"shout to {target}", False, str(error))
        continue
    got = receive(4, text)
    ok = got is not None and socket.inet_ntoa(got[12:16]) == US
    check(f"shout to {target}", ok)

for target in (US, "10.127.255.255", "255.255.255.255"):
    text = f"hello at {target}".encode()
    friend.sendto(bytes([0xAA, 1, DATA, 0]) + packet(target, text), ("100.64.1.2", 9909))
    try:
        got, sender = game.recvfrom(4096)
    except socket.timeout:
        got, sender = b"", ("", 0)
    check(f"friend's packet to {target}", got == text and sender == (FRIEND, 5555))

sys.exit(failures > 0)
