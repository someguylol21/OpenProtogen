# Test script, needs DEBUG_MODE build and Linux
# Vibecoded, I wanted a quick script for geometry dash
#!/usr/bin/env python3
import signal
import sys

import serial
from evdev import UInput, ecodes as e

PORT = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyUSB0"
BAUD = 115200

# Create a virtual mouse. Works on Wayland and X11.
ui = UInput({e.EV_KEY: [e.BTN_LEFT]}, name="openprotogen-boop-mouse")

button_down = False
stop = False


def set_left_down(down: bool) -> None:
    print("state:", down)
    global button_down
    if down == button_down:
        return

    button_down = down
    ui.write(e.EV_KEY, e.BTN_LEFT, 1 if down else 0)
    ui.syn()


def handle_signal(_signum, _frame):
    global stop
    stop = True


signal.signal(signal.SIGINT, handle_signal)
signal.signal(signal.SIGTERM, handle_signal)

try:
    with serial.Serial(PORT, BAUD, timeout=0.1) as ser:
        while not stop:
            data = ser.read(ser.in_waiting or 1)
            for b in data:
                if b == ord("1"):
                    set_left_down(True)
                elif b == ord("0"):
                    set_left_down(False)
finally:
    # Always release the button when the script exits.
    set_left_down(False)
    ui.close()