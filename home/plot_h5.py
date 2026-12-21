#!/usr/bin/env python3
import json, sys, math
from datetime import datetime, timedelta
import matplotlib
import matplotlib.pyplot as plt
import numpy as np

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
#recs = [l for l in recs if l["t"] >= grens]

tprev = 0.0
rv = []
for rec in recs:
    if rec["t"] > tprev and rec["t"] >= grens:      # Some records overlap, due to the RTC of the C6. Filter them out.
        rv.append(rec)
        tprev = rec["t"]
recs = rv

if not recs:
    sys.exit("geen data in venster")


T = [datetime.fromtimestamp(l["t"] / 1_000_000) for l in recs]

fig, (ax1, ax2, ax3, ax4, ax5) = plt.subplots(5, 1, sharex=True, figsize=(14, 9))
fig.suptitle(f"{s}, laatste {UREN:g} uur")

for kanaal, as_, titel in ((("magx","magy","magz"), ax1, "magneet (counts)"),
                           (("accx","accy","accz", "acc"), ax2, "accel (counts)"),
                           (("rotx","roty","rotz"), ax3, "gyro (counts)")):
    for kanaal_ in kanaal:
        if kanaal_ == "acc":
            acc = [ math.hypot(l["accx"], l["accy"], l["accz"]) for l in recs ]
            as_.plot(T, acc, label=kanaal_)
        else:
            as_.plot(T, [l[kanaal_] for l in recs], label=kanaal_)
    as_.set_ylabel(titel)
    as_.legend(loc="upper right", fontsize=8)
    as_.grid(True, alpha=0.3)
    as_.set_ylabel(titel)

def avgarr(x):
    sumx = 0
    count = 0
    for x_ in x:
        sumx += x_
        count += 1
    return sumx/count

def intarr(x):  
    sum = 0.0
    rv = []
    for x_ in x:
        sum += x_
        rv.append(sum)
    return rv

def diffarr(x):
    x1 = x[0]
    rv = []
    for x_ in x:
        x2 = x_
        rv.append(x2-x1)
        x1 = x2
    return rv

def lpfarr(arrt, arrx, tau):
    rv = []
    prevt = arrt[0]
    y = arrx[0] #avg(arrx)
    for t, x in zip(arrt, arrx):
        if len(rv):
            dt = t - prevt
            prevt = t
            if isinstance(dt, datetime):
                dt = dt.timestamp()
            if isinstance(dt, timedelta):
                dt = dt.total_seconds()
            a = math.exp(-dt/tau)
            y = a * y + (1-a) * x
        rv.append(y)
    return rv

def hpfarr(arrt, arrx, tau):
    lpa = lpf(arrt, arrx, tau)
    rv = []
    for lpv, x in zip(lpa, arrx):
        rv.append(x-lpv)
    return rv;

def absarr(arrx):
    rv = []
    for x in arrx:
        rv.append(abs(x))
    return rv



magx = []
grx = []
gry = []
grz = []
yaw = []
yaw_lp = 0.0
yaw_lp_arr = []
tip = []
heading = []
yaw_sum = 0
heading_lp = []
heading_lp_y = 0.0
unrest_start = 0
unrest = []
for r in recs:
    a = np.array([r["accx"], r["accy"],r["accz"]])  # a is total acceleration vector, assumed to be caused 100% by gravity
    g_hat = a / np.linalg.norm(a)                   # a_hat is the unit vector, carrying only direction of gravity
    grx.append( g_hat[0] )
    gry.append( g_hat[1] )
    grz.append( g_hat[2] )
    w = np.array([r["rotx"], r["roty"], r["rotz"]]) # w is the total rotation vector.
    yaw_ = np.dot(w, g_hat)                         # yaw_ is the amount of rotation around the a_hat (gravity) direction.

    yaw.append( yaw_ )
    tip.append( np.linalg.norm(w - yaw_ * g_hat) )

    yaw_lp = 0.999 * yaw_lp + 0.001 * abs(yaw_)
    yaw_lp_arr.append(yaw_lp)

    h1 = yaw_sum
    yaw_sum = yaw_sum + yaw_lp                        # Integrate yaw
    heading.append(yaw_sum)
    h2 = yaw_sum

    unrest.append( unrest_start * 0.999 + abs(h2-h1) * 0.001 )
    unrest_start = unrest[-1]

    heading_lp_y = 0.99 * heading_lp_y + 0.01 * yaw_sum
    heading_lp.append( heading_lp_y )
    
    magx.append(r["magx"])

absmagx = absarr(magx)
lpfabsmagx = lpfarr(T, absmagx, 1000)

#ax4.plot(T, grx, label="gravity angle x")
#ax4.plot(T, gry, label="gravity angle y")
#ax4.plot(T, grz, label="gravity angle z")
ax4.plot(T, yaw_lp_arr, label="abs(yaw)->lp")
ax4.set_ylabel("unrest")
ax4.legend(loc="upper right", fontsize=8)
ax4.grid(True, alpha=0.3)

#ax5.plot(T, lpfarr(T, hpfarr(T, magx, 10000), 10), label="unrest")
ax5.plot(T, lpfarr(T, absarr(lpfarr(T, diffarr(magx), 1)), 1000), label="unrest")
ax5.set_ylabel("test")
ax5.legend(loc="upper right", fontsize=8)
ax5.grid(True, alpha=0.3)

ax5.set_xlabel("tijd")
fig.tight_layout()
if headless:
    uit = f"{s}_{UREN:g}u.png"
    fig.savefig(uit, dpi=120)
    print(f"{len(recs)} records geplot -> {uit}")
else:
    plt.show()

