#!/usr/bin/env python3
import sys, math, dbrw, time
from datetime import datetime, timedelta
import matplotlib
import matplotlib.pyplot as plt
import numpy as np

HOURS = 24
GAP_US = 1.5 * 1_000_000
headless = False

if headless:
    matplotlib.use("Agg")  # 2B is headless

if len(sys.argv) < 2:
    sys.exit(f"usage: {sys.argv[0]} <sheep> [hours]")
s = sys.argv[1]
if len(sys.argv) > 2:
    HOURS = float(sys.argv[2])

names = []
for name, fw, last_seen, last_t, vbat in dbrw.status():
    names.append(name)

if s not in names:
    sys.exit(f"No sheep {s!r} in database")

datadb = dbrw.columns(s, since_s=time.time()-HOURS*3600)

data = {} # Dict of lists, just as datadb. Only this one is with gaps.
for d in datadb:
    data[d] = []

# Find gaps and put them straight in the dataset. No separate gap list.
for d in datadb:
    data[d].append( datadb[d][0] )
for i in range(1, len(datadb["t"])):       # For each record line starting from 1
    if (datadb["t"][i] - datadb["t"][i-1]) >= GAP_US:
        for d in datadb:
            if d == "t":
                data["t"].append( (datadb["t"][i] + datadb["t"][i-1])/2 )
            else:
                data[d].append( float("nan") )
    for d in datadb:
        data[d].append( datadb[d][i] )    

T = [datetime.fromtimestamp(d / 1_000_000) for d in data["t"]]

fig, (ax1, ax2, ax3, ax4, ax5) = plt.subplots(5, 1, sharex=True, figsize=(14, 9))
fig.suptitle(f"{s}, last {HOURS:g} hour")

for kanaal, as_, titel in ((("magx","magy","magz"), ax1, "magne (counts)"),
                           (("accx","accy","accz", "acc"), ax2, "accel (counts)"),
                           (("rotx","roty","rotz"), ax3, "gyro (counts)")):
    for kanaal_ in kanaal:
        if kanaal_ == "acc":
            acc = []
            for x, y, z in zip(data["accx"], data["accy"], data["accz"]):
                acc.append( math.hypot(x, y, z) )
            as_.plot(T, acc, label=kanaal_)
        else:
            as_.plot(T, data[kanaal_], label=kanaal_)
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

def _lpfarr(arrt, arrx, tau, begin=None):
    rv = []
    prevt = arrt[0]
    if begin == None:
        y = arrx[0] #avg(arrx)
    else:
        y = begin
    for t, x in zip(arrt, arrx):
        if len(rv):
            dt = t - prevt
            prevt = t
            if isinstance(dt, datetime):
                dt = dt.timestamp()
            if isinstance(dt, timedelta):
                dt = dt.total_seconds()
            a = math.exp(-dt/tau)
            if not math.isnan(x):
                y = a * y + (1-a) * x
                rv.append(y)
            else:
                rv.append( float("nan") )
        else:
            rv.append(y)
    return rv

def lpfarr(t, x, tau, begin=None):
    if begin == None:
        y = x[0]
    else:
        y = begin
    rv = [y]
    prevt = t[0]
    for i in range(1, len(t)):
        dt = t[i] - t[i-1]
        if isinstance(dt, datetime):
            dt = dt.timestamp()
        if isinstance(dt, timedelta):
            dt = dt.total_seconds()
        if math.isnan(x[i]) or math.isnan(x[i-1]):
            rv.append( float("nan") );
        else:
            a = math.exp(-dt/tau)
            y = a * y + (1-a) * x[i]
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

def yrange(arrx, min, max):
    rv = []
    for x in arrx:
        rv.append((x-min) / (max-min))
    return rv

def unit(arrx):
    min = 0.0
    max = 0.0
    for x in arrx:
        if x < min and not math.isnan(x):
            min = x
        if x > max and not math.isnan(x):
            max = x
    return yrange(arrx, min, max)

grx = [] 
gry = [] 
grz = [] 
yaw = [] 
for ax, ay, az, rx, ry, rz in zip(data["accx"], data["accy"], data["accz"], data["rotx"], data["roty"], data["rotz"]):
    if not math.isnan(ax) and not math.isnan(ay) and not math.isnan(az) and not math.isnan(rx) and not math.isnan(ry) and not math.isnan(rz):
        a = np.array([ax, ay, az])                      # a is total acceleration vector, assumed to be caused 100% by gravity
        n = np.linalg.norm(a)
        if n < 1e-6:
            grx.append(grx[-1] if grx else 0.0)
            gry.append(gry[-1] if gry else 0.0)
            grz.append(grz[-1] if grz else 0.0)
            yaw.append(yaw[-1] if yaw else 0.0)
            continue;
        g_hat = a / n                                  # a_hat is the unit vector, carrying only direction of gravity
        grx.append( g_hat[0] )
        gry.append( g_hat[1] )
        grz.append( g_hat[2] )
        w = np.array([rx, ry, rz])                     # w is the total rotation vector.
        yaw_ = np.dot(w, g_hat)                        # yaw_ is the amount of rotation around the a_hat (gravity) direction.
        yaw.append( yaw_ )
    else: # Any of the inputs ARE nan:
        yaw.append( float("nan") )

yaw_abs = absarr(lpfarr(T, yaw, 15))
ax4.plot(T, unit(lpfarr(T, yaw_abs, 200)), label=f"yaw->lpf({15})->abs->lpf({200})")
magx_abs = absarr(lpfarr(T, diffarr(T, data["magx"]), 400))
ax4.plot(T, unit(lpfarr(T, magx_abs, 400)), label=f"diff(magx)->lpf({400})->abs->lpf({400})")

ax4.set_ylabel("unrest")
ax4.legend(loc="upper right", fontsize=8)
ax4.grid(True, alpha=0.3)

#for a in [100, 200, 300, 400, 500, 700, 900, 1200]:
#    for b in [1]:
#        ax5.plot(TG, gapped(unit(lpfarr(T, absarr(lpfarr(T, diffarr(T, data["magx"]), a)), a))), label=f"diff(magx)->lpf({a})->abs->lpf({a})")
#ax5.plot(TG, gapped(unit(intarr(T, yaw_abs))), label=f"sum(yaw_abs)")
#ax5.plot(TG, gapped(unit(intarr(T, magx_abs))), label=f"sum(magx_abs)")

tau = 20_000
ax5.plot(T, lpfarr(T, yaw_abs, tau, begin=60), label=f"yaw->lpf({15})->abs->lpf({tau})")
ax5.axhline(y=29, color='red', linestyle='--')
ax5.axhline(y=100, color='orange', linestyle='--')

ax5.set_ylabel("alarm")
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

