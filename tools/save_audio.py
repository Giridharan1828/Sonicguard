"""
SonicGuard - save_audio.py
Records labelled WAV clips from the ESP32 recorder sketch.

Setup (once):   pip install pyserial
Usage:          python save_audio.py COM5 normal --clips 8
                python save_audio.py COM5 loose_blade --clips 8
                python save_audio.py COM5 blocked_airflow --clips 8
(Linux/Mac port looks like /dev/ttyUSB0. Close Arduino Serial Monitor first.)

Files are saved in the 'recordings' folder as  <label>.<number>.wav
Edge Impulse reads the label from the part before the first dot.
"""
import argparse
import array
import os
import sys
import time
import wave

import serial

ap = argparse.ArgumentParser()
ap.add_argument("port", help="serial port, e.g. COM5 or /dev/ttyUSB0")
ap.add_argument("label", help="class name, e.g. normal / loose_blade")
ap.add_argument("--clips", type=int, default=6, help="how many clips to record")
ap.add_argument("--seconds", type=int, default=10, help="must match RECORD_SECONDS in the sketch")
ap.add_argument("--rate", type=int, default=16000, help="must match SAMPLE_RATE in the sketch")
ap.add_argument("--baud", type=int, default=921600, help="must match BAUD in the sketch")
args = ap.parse_args()

os.makedirs("recordings", exist_ok=True)
need = args.rate * args.seconds * 2  # bytes (16-bit samples)

ser = serial.Serial(args.port, args.baud, timeout=3)
print("Opening port... (the ESP32 restarts, please wait)")
time.sleep(3)

existing = [f for f in os.listdir("recordings") if f.startswith(args.label + ".")]
start_index = len(existing) + 1

for i in range(args.clips):
    number = start_index + i
    input(f"\n[{i + 1}/{args.clips}] Machine in '{args.label}' state. "
          f"Press Enter to record {args.seconds} s... ")
    ser.reset_input_buffer()
    ser.write(b"g")
    t0 = time.time()
    data = b""
    while len(data) < need and (time.time() - t0) < args.seconds + 10:
        data += ser.read(need - len(data))
    elapsed = time.time() - t0

    if len(data) < need:
        print(f"  !! Only got {len(data)} of {need} bytes. Skipped. "
              f"Try --baud 460800 (and change BAUD in the sketch).")
        continue

    samples = array.array("h")
    samples.frombytes(data)
    if sys.byteorder == "big":
        samples.byteswap()
    peak = max(abs(s) for s in samples)

    path = os.path.join("recordings", f"{args.label}.{number:03d}.wav")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(args.rate)
        w.writeframes(data)

    print(f"  saved {path}  (peak {peak}, took {elapsed:.1f} s)")
    if elapsed > args.seconds * 1.15:
        print("  !! Recording took longer than expected: the ESP32 may not be "
              "sampling at 16 kHz. Tell Claude the number above.")
    if peak < 300:
        print("  !! Very quiet. Turn the MAX4466 gain screw up or move the mic closer.")
    if peak > 32000:
        print("  !! Clipping. Turn the gain screw down or move the mic back.")

ser.close()
print("\nDone. Upload the files in 'recordings' to Edge Impulse.")
