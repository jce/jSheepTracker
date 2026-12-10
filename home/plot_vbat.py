#!/bin/python3
import json
from datetime import datetime
import matplotlib.pyplot as plt

GAP_S = 60

db = json.load(open("db.json"))

fig, ax = plt.subplots(figsize=(10, 5))

for sid, s in db["sheep"].items():
    recs = [r for r in s["data"] if "vbat" in r and "t" in r]
    recs.sort(key=lambda r:  r["t"])
    t, v = [], []
    prev = None
    for r in recs:
        ts = r["t"] / 1_000_000
        if prev is not None and ts-prev > GAP_S:
            t.append(datetime.fromtimestamp((ts+prev)/2))
            v.append(float("nan"))
        t.append(datetime.fromtimestamp(ts))
        v.append(r["vbat"])
        prev = ts
    ax.plot(t, v, marker=".", ms=2, label=f"{sid} ({v[-1]/1000:.2f} V)")

ax.set_xlabel("tijd")
ax.set_ylabel("accuspanning (V)")
ax.legend()
ax.grid(alpha=0.3)
fig.autofmt_xdate()
plt.tight_layout()
plt.show()
