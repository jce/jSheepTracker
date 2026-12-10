#!/bin/python3
import json
from datetime import datetime
import matplotlib.pyplot as plt

GAP_S = 60

db = json.load(open("db.json"))

fig, ax = plt.subplots(figsize=(10, 5))
ax2 = ax.twinx()

for sid, s in db["sheep"].items():
    recs = [r for r in s["data"] if "vbat" in r and "t" in r]
    recs.sort(key=lambda r:  r["t"])
    t, v, a = [], [], []
    prev = None
    for r in recs:
        ts = r["t"] / 1_000_000
        if prev is not None and ts-prev > GAP_S:
            t.append(datetime.fromtimestamp((ts+prev)/2))
            v.append(float("nan"))
            a.append(float("nan"))
        t.append(datetime.fromtimestamp(ts))
        
        v.append(r["vbat"] / 1000 if "vbat" in r else float("nan"))
        a.append(r["adcbat"] if "adcbat" in r else float("nan")) 
        prev = ts
    ax.plot(t, v, marker=".", ms=2, label=f"{sid} ({v[-1]:.2f} V)")
    ax2.plot(t, a, marker=".", ms=2, alpha=0.5, label=f"{sid} bat adc (raw)")

ax.set_xlabel("tijd")
ax.set_ylabel("accuspanning (V) (links)")
ax2.set_ylabel("ADC-counts, ruw (rechts)")
ax.legend()
ax.grid(alpha=0.3)
fig.autofmt_xdate()
plt.tight_layout()
plt.show()
