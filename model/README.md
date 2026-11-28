# Model

The trained model is exported from Edge Impulse as an Arduino library (`SonicGuard_inferencing`) and is included in this folder as a .zip.

- Classes: normal, silence, noise, loose_blade, blocked
- Window 1000 ms, step 500 ms, 16 kHz, MFE features, int8 quantised
- The training recordings are not published. To train on your own machine, record your own clips with `tools/save_audio.py` (see the main README).