#!/bin/python3
#import json
import dbrw
from datetime import datetime
import matplotlib.pyplot as plt

GAP_S = 60

#db = json.load(open("db.json"))

fig, ax = plt.subplots(figsize=(10, 5))

for name, fw, last_seen, last_t, vbat in dbrw.status():
    #recs = [r for r in s["data"] if "vbat" in r and "t" in r]
    d = dbrw.columns(name, cols=["t", "vbat"])
    #recs.sort(key=lambda r:  r["t"])
    t, v = [], []
    prev = None
    for t_us, vbat in zip(d["t"], d["vbat"]):
        if vbat is None:
            continue
        ts = t_us / 1_000_000
        if prev is not None and ts-prev > GAP_S:
            t.append(datetime.fromtimestamp((ts+prev)/2))
            v.append(float("nan"))
        t.append(datetime.fromtimestamp(ts))
        v.append(vbat)
        prev = ts
    if t:
        ax.plot(t, v, marker=".", ms=2, label=f"{name} ({vbat/1000:.2f} V)")

ax.set_xlabel("tijd")
ax.set_ylabel("accuspanning (mV)")
ax.legend()
ax.grid(alpha=0.3)
fig.autofmt_xdate()
plt.tight_layout()
plt.show()
