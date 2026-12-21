"""Turn a heartbeat recording (sigrok .sr from assets/heartbeat) into the LED brightness,
one byte per millisecond (0 = dark, 255 = fully on), for the simulator.

The setup dims the LED with a 4.4 kHz PWM. The sensor in the recordings is overdriven: it
sits at the rail while the LED is on, so the share of time spent near the rail is the duty.
Above 3.1 V, minus 8 % for the slow fall, matches team 32's table of light states
(square high 100 %, ECG R top 96 %, baseline 16 %, dark 0).

    python3 sr2duty.py ../../assets/heartbeat/*.sr      writes ../data/<name>.duty
"""
import os
import sys
import zipfile

import numpy as np

RATE = 200_000          # samples per second in the recordings
PER_MS = RATE // 1000

out_dir = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data")
for path in sys.argv[1:]:
    z = zipfile.ZipFile(path)
    parts = sorted((n for n in z.namelist() if n.startswith("analog-1-1-")),
                   key=lambda n: int(n.rsplit("-", 1)[1]))
    x = np.concatenate([np.frombuffer(z.read(p), dtype="<f4") for p in parts])
    on = (x > 3.1).astype(float)
    on = on[:len(on) // PER_MS * PER_MS].reshape(-1, PER_MS).mean(axis=1)
    duty = np.clip((on - 0.08) / 0.92, 0, 1)
    name = os.path.basename(path)[:-3]
    (duty * 255 + 0.5).astype(np.uint8).tofile(os.path.join(out_dir, name + ".duty"))
    print(f"{name}: {len(duty)} ms")
