import sys, math, dbrw, time
from datetime import datetime, timedelta
import matplotlib
import matplotlib.pyplot as plt
import numpy as np
import plot_C

GAP = 1.5

def plot_sheep_graphs():
    names = []
    for name, fw, last_seen, last_t, vbat in dbrw.status():
        names.append(name)

    for s in names:
        now = time.time()
        plot_sheep_graph(s, now-12*3600, now)

def plot_sheep_graph(s, start, end):
    cols = ["t","accx", "accy", "accz", "rotx", "roty", "rotz"]
    datadb = dbrw.columns(s, since_s=start, until_s=end, cols=cols)
    
    # Find gaps and mark them approptiately
    data = {}
    for d in datadb:
        data[d] = [ datadb[d][0] ]
    for i in range(1, len(datadb["t"])):
        if datadb["t"][i] - datadb["t"][i-1] > GAP * 1_000_000:
            for d in datadb:
                if d == "t":
                    data["t"].append( (datadb["t"][i] + datadb["t"][i-1])/2 )
                else:
                    data[d].append( float("nan") )
        for d in datadb:
            data[d].append(datadb[d][i])
    
    # Translate the us timestamps to s timestamps.
    data["t"] = [ t / 1_000_000 for t in data["t"] ]
    # And timestamps are usefull as well
    T = [datetime.fromtimestamp(d) for d in data["t"]]

    # Calculate the yaw.
    yaw = []
    for ax, ay, az, rx, ry, rz in zip(data["accx"], data["accy"], data["accz"], data["rotx"], data["roty"], data["rotz"]):
        if not math.isnan(ax) and not math.isnan(ay) and not math.isnan(az) and not math.isnan(rx) and not math.isnan(ry) and not math.isnan(rz):
            a = np.array([ax, ay, az])                      # a is total acceleration vector, assumed to be caused 100% by gravity
            n = np.linalg.norm(a)
            if n < 1e-6:
                yaw.append(yaw[-1] if yaw else 0.0)
                continue;
            g_hat = a / n                                  # g_hat is the unit vector, carrying only direction of gravity
            w = np.array([rx, ry, rz])                     # w is the total rotation vector.
            yaw_ = np.dot(w, g_hat)                        # yaw_ is the amount of rotation around the a_hat (gravity) direction.
            yaw.append( yaw_ )
        else: # Any of the inputs are nan:
            yaw.append( float("nan") )

    # Build up the graph
    matplotlib.use("Agg")
    fig, (ax1, ax2) = plt.subplots(2, 1, sharex=True, figsize=(12,2), dpi=100)
    fig.subplots_adjust(left=0,right=1,bottom=0,top=1,hspace=0,wspace=0)
    ax1.grid(True, alpha=0.3)
    ax2.grid(True, alpha=0.3)

    # Filters from plot_C. Build the activity graph
    yaw_abs = plot_C.absarr(plot_C.lpfarr(data["t"], yaw, 15))
    unrest = plot_C.lpfarr(data["t"], yaw_abs, 20_000, begin=(29+100)/2)
    ax1.plot(T, unrest)
    ax1.axhline(y=29, color='red', linestyle='--')
    ax1.axhline(y=100, color='red', linestyle='--')

    # Build the switches graph
    yaw_abs_lpf = plot_C.lpfarr(data["t"], yaw_abs, 200)
    hy, y = plot_C.hyst(yaw_abs_lpf, 50, 20)
    ax2.plot(T, y)
    cpht, cphv = plot_C.changes_per_hour(data["t"], y)
    cpht.append(cpht[-1]+1)       # For the step function to draw the last step
    cphv.append(cphv[-1]) 
    cphT = [datetime.fromtimestamp(d * 3600) for d in cpht]
    ax2.step(cphT, cphv, where="post")
    ax2.axhline(y=5.5, color='red', linestyle='--')
    ax2.set_xlim(T[0], T[-1])

    fig.savefig(f"graphs/{s}.png", dpi=100)
    plt.close(fig)


