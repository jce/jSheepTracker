#!/bin/python3
import json, sys
from datetime import datetime

if len(sys.argv) < 2:
    sys.exit(f"gebruik: {sys.argv[0]} <sheepname>")
s = sys.argv[1]

db = json.load(open("db.json"))

if s not in db["sheep"]:
    print("No such sheep in db")
    exit()

for l in db["sheep"][s]["data"]:
    print(f"{datetime.fromtimestamp(l['t'] / 1_000_000)} {l['magx']} {l['magy']} {l['magz']} {l['accx']} {l['accy']} {l['accz']} {l['rotx']} {l['roty']} {l['rotz']} {l['vbat']} {l['temp']}")
