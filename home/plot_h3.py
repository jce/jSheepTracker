#!/usr/bin/env python3
"""Plot de laatste N uur ruwe sensor-data van een schaap."""
import json, sys, math
from datetime import datetime

import matplotlib
import matplotlib.pyplot as plt

DB = "db.json"
UREN = 2
headless = False

if headless:
    matplotlib.use("Agg")  # 2B is headless

if len(sys.argv) < 2:
    sys.exit(f"gebruik: {sys.argv[0]} <schaap> [uren] [db.json]")
s = sys.argv[1]
if len(sys.argv) > 2:
    UREN = float(sys.argv[2])
if len(sys.argv) > 3:
    DB = sys.argv[3]

db = json.load(open(DB))
if s not in db["sheep"]:
    sys.exit(f"geen schaap {s!r} in {DB}")

recs = db["sheep"][s]["data"]
t_now = recs[-1]["t"]
grens = t_now - int(UREN * 3_600 * 1_000_000)
recs = [l for l in recs if l["t"] >= grens]
if not recs:
    sys.exit("geen data in venster")

T = [datetime.fromtimestamp(l["t"] / 1_000_000) for l in recs]

fig, (ax1, ax2, ax3, ax4, ax5) = plt.subplots(5, 1, sharex=True, figsize=(14, 9))
fig.suptitle(f"{s}, laatste {UREN:g} uur")

for kanaal, as_, titel in ((("magx","magy","magz"), ax1, "magneet (counts)"),
                           (("accx","accy","accz", "acc"), ax2, "accel (counts)"),
                           (("rotx",), ax3, "gyro (counts)"),
                           (("roty",), ax4, "gyro (counts)"),
                           (("rotz",), ax5, "gyro (counts)")):
    for kanaal_ in kanaal:
        if kanaal_ == "acc":
            acc = [ math.hypot(l["accx"], l["accy"], l["accz"]) for l in recs ]
            as_.plot(T, acc, label=kanaal_)
        else:
            as_.plot(T, [l[kanaal_] for l in recs], label=kanaal_)
    as_.set_ylabel(titel)
    as_.legend(loc="upper right", fontsize=8)
    as_.grid(True, alpha=0.3)

ax5.set_xlabel("tijd")
fig.tight_layout()
if headless:
    uit = f"{s}_{UREN:g}u.png"
    fig.savefig(uit, dpi=120)
    print(f"{len(recs)} records geplot -> {uit}")
else:
    plt.show()

