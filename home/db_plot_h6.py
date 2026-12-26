#!/usr/bin/env python3
import sys, math, dbrw, time
from datetime import datetime, timedelta
import matplotlib
import matplotlib.pyplot as plt
import numpy as np

UREN = 24
GAP_US = 60 * 1_000_000
headless = False

if headless:
    matplotlib.use("Agg")  # 2B is headless

if len(sys.argv) < 2:
    sys.exit(f"gebruik: {sys.argv[0]} <schaap> [uren]")
s = sys.argv[1]
if len(sys.argv) > 2:
    UREN = float(sys.argv[2])

names = []
for name, fw, last_seen, last_t, vbat in dbrw.status():
    names.append(name)

if s not in names:
    sys.exit(f"No sheep {s!r} in database")

data = dbrw.columns(s, since_s=time.time()-UREN*3600)
gaps = [i for i in range(1, len(data["t"])) if data["t"][i] - data["t"][i-1] > GAP_US]
t_now = data["t"][-1]
grens = t_now - int(UREN * 3_600 * 1_000_000)

T = [datetime.fromtimestamp(d / 1_000_000) for d in data["t"]]

def gapped(arr):
    """Copy of a per-record array with NaN inserted at each gap start.
    The line breaks at the NaN; derived arrays work the same way."""
    if not gaps:
        return arr
    out = []
    prev = 0
    for i in gaps:
        out.extend(arr[prev:i])
        out.append(float("nan"))
        prev = i
    out.extend(arr[prev:])
    return out

def gapped_T():
    """Timestamps for plotting, with the gap midpoint inserted
    at the same positions, so T and values stay index-aligned."""
    if not gaps:
        return T
    out = []
    prev = 0
    for i in gaps:
        out.extend(T[prev:i])
        out.append(datetime.fromtimestamp(
            (data["t"][i] + data["t"][i-1]) / 2 / 1_000_000))
        prev = i
    out.extend(T[prev:])
    return out

TG = gapped_T()

fig, (ax1, ax2, ax3, ax4, ax5) = plt.subplots(5, 1, sharex=True, figsize=(14, 9))
fig.suptitle(f"{s}, laatste {UREN:g} uur")

for kanaal, as_, titel in ((("magx","magy","magz"), ax1, "magneet (counts)"),
                           (("accx","accy","accz", "acc"), ax2, "accel (counts)"),
                           (("rotx","roty","rotz"), ax3, "gyro (counts)")):
    for kanaal_ in kanaal:
        if kanaal_ == "acc":
            acc = []
            for x, y, z in zip(data["accx"], data["accy"], data["accz"]):
                acc.append( math.hypot(x, y, z) )
            as_.plot(TG, gapped(acc), label=kanaal_)
        else:
            as_.plot(TG, gapped(data[kanaal_]), label=kanaal_)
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

def intarr(tin, xin):  
    sum = 0.0
    t1 = tin[0]
    x1 = xin[0]
    rv = []
    for t2, x2 in zip(tin, xin):
        dt = (t2-t1).total_seconds()
        sum += ((x1+x2)/2) * dt
        rv.append(sum)
        t1 = t2
        x1 = x2
    return rv

def diffarr(tin, xin):
    t1 = tin[0]
    x1 = xin[0]
    rv = []
    for t2, x2 in zip(tin, xin):
        dt = (t2-t1).total_seconds()
        if (dt == 0.0):
            dt = 1.0
        rv.append((x2-x1)/dt)
        t1 = t2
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

def unit(arrx):
    min = 0.0
    max = 0.0
    for x in arrx:
        if x < min and not math.isnan(x):
            min = x
        if x > max and not math.isnan(x):
            max = x
    rv = []
    for x in arrx:
        rv.append((x-min) / (max-min))
    return rv

grx = [] 
gry = [] 
grz = [] 
yaw = [] 
tip = []
for ax, ay, az, rx, ry, rz in zip(data["accx"], data["accy"], data["accz"], data["rotx"], data["roty"], data["rotz"]):
    a = np.array([ax, ay, az])                      # a is total acceleration vector, assumed to be caused 100% by gravity
    n = np.linalg.norm(a)
    if n < 1e-6:
        grx.append(grx[-1] if grx else 0.0)
        gry.append(gry[-1] if gry else 0.0)
        grz.append(grz[-1] if grz else 0.0)
        yaw.append(yaw[-1] if yaw else 0.0)
        tip.append(tip[-1] if tip else 0.0)
        continue;
    g_hat = a / n                                  # a_hat is the unit vector, carrying only direction of gravity
    grx.append( g_hat[0] )
    gry.append( g_hat[1] )
    grz.append( g_hat[2] )
    w = np.array([rx, ry, rz])                     # w is the total rotation vector.
    yaw_ = np.dot(w, g_hat)                        # yaw_ is the amount of rotation around the a_hat (gravity) direction.

    yaw.append( yaw_ )
    tip.append( np.linalg.norm(w - yaw_ * g_hat) )

yaw_abs = absarr(yaw)
yaw_lp = lpfarr(T, yaw_abs, 1000)
yaw_lp_sum = intarr(T, yaw_lp)

#ax4.plot(TG, gapped(yaw_lp), label="abs(yaw)->lp")
for a in [200]:
    for b in [0.1, 1, 8, 10, 12, 18, 25]:
        ax4.plot(TG, gapped(unit(lpfarr(T, absarr(lpfarr(T, yaw, b)), a))), label=f"yaw->lpf({b})->abs->lpf({a})")

ax4.set_ylabel("unrest")
ax4.legend(loc="upper right", fontsize=8)
ax4.grid(True, alpha=0.3)

for a in [100, 200, 300, 400]:
    for b in [100, 200, 300, 400]:
        ax5.plot(TG, gapped(unit(lpfarr(T, absarr(lpfarr(T, diffarr(T, data["magx"]), a)), b))), label=f"diff(magx)->lpf({a})->abs->lpf({b})")
ax5.set_ylabel("unrest")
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

