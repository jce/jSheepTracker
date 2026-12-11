#!/bin/python3
import json
from datetime import datetime
import matplotlib.pyplot as plt
import pandas as pd

sheep = "DevSheep"
db = json.load(open("db.json"))

recs = db["sheep"][sheep]["data"]
t_s = [r["t"] / 1_000_000 for r in recs]
vbat = [r["vbat"] / 1000 for r in recs]

s = pd.Series(vbat, index=pd.to_datetime(t_s, unit="s")).sort_index()
per_min = s.resample("1min").agg(["min", "max", "mean"])

fig, ax = plt.subplots(figsize=(12, 4))
ax.fill_between(per_min.index, per_min["min"], per_min["max"], alpha=0.25, label="min-max per minuut")
ax.plot(per_min.index, per_min["mean"], lw=1.2, label="gemiddelde")

ax.set_xlabel("tijd")
ax.set_ylabel("accuspanning (V)")
ax.set_title(sheep)
ax.legend()
plt.show()
