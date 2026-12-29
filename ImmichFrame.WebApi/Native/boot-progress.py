#!/usr/bin/python3
"""Show startup activity using the same small renderer as the slideshow."""
import ctypes
import os
from pathlib import Path
import signal
import socket
import time

running = True

def stop(*_):
    global running
    running = False

signal.signal(signal.SIGTERM, stop)
signal.signal(signal.SIGINT, stop)
lib = ctypes.CDLL(str(Path(__file__).with_name("libimmichframe-display.so")))
lib.frame_open.argtypes = [ctypes.c_int, ctypes.c_int]
lib.frame_draw.argtypes = [ctypes.c_char_p, ctypes.c_int]
lib.frame_close.argtypes = []
lib.frame_close.restype = None
lib.frame_error.restype = ctypes.c_char_p
try:
    if lib.frame_open(800, 600) != 0:
        raise RuntimeError(lib.frame_error().decode())
    began = time.monotonic()
    ready_at = None
    notified = False
    while running:
        elapsed = int(time.monotonic() - began)
        spinner = "|/-\\"[elapsed % 4]
        text = f"Starting ImmichFrame... {spinner} {elapsed}s"
        if lib.frame_draw(text.encode(), 0) != 0:
            break
        if not notified:
            address = os.environ.get("NOTIFY_SOCKET")
            if address:
                if address.startswith("@"):
                    address = "\0" + address[1:]
                with socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM) as notify:
                    notify.connect(address)
                    notify.sendall(b"READY=1")
            notified = True
        try:
            with socket.create_connection(("127.0.0.1", 8080), timeout=0.1):
                if ready_at is None:
                    ready_at = time.monotonic()
        except OSError:
            ready_at = None
        # Allow the native display thread time to present its first frame.
        if ready_at is not None and time.monotonic() - ready_at >= 2:
            break
        time.sleep(0.2)
finally:
    lib.frame_close()
