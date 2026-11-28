# SonicGuard

### An on-device AI "ear" for machines

![ESP32](https://img.shields.io/badge/Board-ESP32-blue) ![TinyML](https://img.shields.io/badge/AI-TinyML-green) ![Edge Impulse](https://img.shields.io/badge/Trained%20with-Edge%20Impulse-orange) ![Offline](https://img.shields.io/badge/Cloud-not%20needed-lightgrey)

SonicGuard listens to a machine (our demo machine is a fan), learns what healthy sound is like, and shows **NORMAL**, **WARNING** or **CRITICAL** with the likely cause.
Everything runs on an ESP32: **no cloud, no internet, and no audio leaves the device.**

Built for the TechGig *Sovereign Technology for India* prototype round (Semiconductors, Electronics & Hardware theme).

---

## The problem

Small factories often run machines until they break. Faults are usually audible early, but nobody can listen to every machine all day, and industrial monitoring is costly, cloud-linked and needs specialists. SonicGuard is a low-cost, offline alternative.

## At a glance

| | |
|---|---|
| **Board** | ESP32 Dev Module |
| **Microphone** | INMP441 (I2S MEMS), about 5 cm from the machine |
| **Model** | Edge Impulse: MFE features + small 1D-conv network, int8 |
| **Classes** | `normal`, `silence`, `noise`, `loose_blade`, `blocked` |
| **Output** | 16x2 LCD and Serial Monitor (115200 baud) |
| **Validation accuracy** | 99.1% |
| **Held-out test accuracy** | 97.74% (14 unseen clips) |
| **Speed / memory** | about 350 ms per window, about 20 KB RAM |
| **Live fan test** | correct status in 6 of 6 cases |

## How it works

1. The INMP441 microphone is read by the ESP32 at 16 kHz.
2. DC offset is removed and the audio is cut into 1-second windows (500 ms step).
3. The Edge Impulse model classifies each window into one of 5 classes.
4. A decision rule turns the result into a status:
   - `normal`, `silence`, `noise` give **NORMAL**
   - confidence under 80% gives **WARNING**
   - a fault (`loose_blade` or `blocked`) at 80% or more gives **CRITICAL**
   - the status changes only after 3 windows in a row agree, so a cough or clap cannot trigger it
5. The status and likely cause show on the LCD and Serial Monitor.

A first model without a `noise` class raised a false CRITICAL on loud music. Adding the class fixed it.

## Demo

| What | Link |
|---|---|
| Live prototype demonstration (video) | [Watch](https://drive.google.com/file/d/1wjuXPSSAfte4UhjEOJ2vTwnacVaT2pqS/view?usp=drive_link) |
| Dashboard output | [View](https://drive.google.com/file/d/1R5OD29lfZ0b3iAfnl7zjCXTODFDIxx3o/view?usp=drive_link) |
| Serial Monitor output | [View](https://drive.google.com/file/d/1neYqqPdNkms8vqN2DNWDQG7KZEr8pzxf/view?usp=drive_link) |

## Hardware and wiring

**INMP441 microphone**

| INMP441 | ESP32 |
|---|---|
| VDD | 3.3V (never 5V) |
| GND | GND |
| L/R | GND |
| SCK | GPIO 14 |
| WS | GPIO 13 |
| SD | GPIO 32 |

**16x2 LCD (4-bit mode)**

| LCD | ESP32 |
|---|---|
| RS | GPIO 19 |
| EN | GPIO 23 |
| D4 | GPIO 18 |
| D5 | GPIO 25 |
| D6 | GPIO 26 |
| D7 | GPIO 27 |
| VCC | VIN (5V) |
| GND, RW | GND |

## Repository layout

```
firmware/sonicguard_lcd/            main classifier + LCD (needs your Edge Impulse library)
firmware/sonicguard_recorder_i2s/   records training audio over USB serial
firmware/optional_dashboard/        offline Wi-Fi dashboard + WhatsApp alert (experimental)
tools/save_audio.py                 saves recorded clips as labelled .wav files
model/                              model notes (see model/README.md)
docs/                               wiring and photos
```

## How to reproduce

1. Upload `firmware/sonicguard_recorder_i2s/sonicguard_recorder_i2s.ino` to the ESP32.
2. Record clips for each class (change COM12 to your port):
   `py tools/save_audio.py COM12 normal --clips 8`
   *(Our own recordings are not published. Record your own clips for your machine.)*
3. Upload the `.wav` files to Edge Impulse (infer label from filename), build the impulse, train, then export the **Arduino library**.
4. In Arduino IDE: Sketch > Include Library > Add .ZIP Library, and choose the exported zip.
5. Open `firmware/sonicguard_lcd/sonicguard_lcd.ino`, change the `#include` line to your library's name, and upload.
6. Keep the microphone at the same spot as when you recorded, and keep `s >> 16` identical in the recorder and the main sketch.

## Limitations

- One fan, one microphone position, about 30 seconds per live test, and only 14 test clips
- Faults are simulated (a weight on a blade, a partly blocked intake)
- The model is specific to the recorded setup, so a new machine or position needs new recordings
- The dashboard and WhatsApp modules are experimental and not fully tested

## Next steps

- Longer continuous runs and a measured false-alarm rate
- Realistic fixed fault tests (for example a clogged intake filter)
- A pilot on real machines
- A healthy-sound-only anomaly layer, to flag faults that were never recorded

## Team

- Akshayaa Elangovan
- S. Giridharan

Easwari Engineering College

## Credits

Model trained with [Edge Impulse](https://edgeimpulse.com).