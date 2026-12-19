"""Small virtual pointer for the private Sway smoke display only."""
import socket
import struct
import time


def request(sock, obj, opcode, data=b""):
    sock.sendall(struct.pack("II", obj, (len(data) + 8) << 16 | opcode) + data)


def connect(path):
    # Bind zwlr_virtual_pointer_manager_v1 version 1. This test client only
    # sends requests after the registry round trip, without a desktop seat.
    sock = socket.socket(socket.AF_UNIX)
    sock.settimeout(3)
    sock.connect(str(path))
    request(sock, 1, 1, struct.pack("I", 2))  # get_registry
    request(sock, 1, 0, struct.pack("I", 3))  # sync
    interface = b"zwlr_virtual_pointer_manager_v1\0"
    name = None
    while True:
        obj, header = struct.unpack("II", sock.recv(8, socket.MSG_WAITALL))
        data = sock.recv((header >> 16) - 8, socket.MSG_WAITALL)
        if obj == 3:
            break
        if obj == 2 and data[8:].startswith(interface):
            name = struct.unpack_from("I", data)[0]
    if name is None:
        raise RuntimeError("private Sway lacks virtual pointer support")
    padded = interface.ljust((len(interface) + 3) & ~3, b"\0")
    request(sock, 2, 0, struct.pack("II", name, len(interface)) + padded + struct.pack("II", 1, 4))
    request(sock, 4, 0, struct.pack("II", 0, 5))  # create_virtual_pointer
    return sock


class Pointer:
    def __init__(self, sock):
        self.sock = sock

    def send(self, opcode, *args):
        now = int(time.monotonic() * 1000) % 2**32
        request(self.sock, 5, opcode, struct.pack("I" * (len(args) + 1), now, *args))
        request(self.sock, 5, 4)  # frame

    def move(self, x, y):
        self.send(1, x, y, 1024, 576)  # logical output at 125% scale

    def click(self):
        self.send(2, 272, 1)
        self.send(2, 272, 0)

    def down(self):
        self.send(3, 0, 10 * 256)  # vertical axis, wl_fixed
