#!/usr/bin/env python3
# db write module for home.py
import pymysql, secret
from pymysql.cursors import SSCursor
import time

INSERT_SQL = (
    "INSERT IGNORE INTO data "
    "(sheep, t, magx, magy, magz, accx, accy, accz, rotx, roty, rotz, vbat, temp) "
    "VALUES (%s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s)"
)

def _connect():
    return pymysql.connect(host=secret.dbhost, user=secret.dbuser,
                           password=secret.dbpass, database=secret.dbname,
                           autocommit=False)

def write(unit, records, fw=None, last_seen=None):
    """Eén POST = één transaction: alles of niets.
       Retourneert het aantal nïeuwe rijen (0 bij een replay)."""
    conn = _connect()
    try:
        c = conn.cursor()

        c.execute("""INSERT INTO sheep (name, fw, last_seen)
                    VALUES (%s, %s, NOW(6))
                    ON DUPLICATE KEY UPDATE 
                    fw=COALESCE(VALUES(fw), fw),
                    last_seen=NOW(6)""",
                    (unit, fw))

        for rec in records:
            c.execute(INSERT_SQL, (
                unit,
                rec["t"],
                rec["magx"], rec["magy"], rec["magz"],
                rec["accx"], rec["accy"], rec["accz"],
                rec["rotx"], rec["roty"], rec["rotz"],
                rec.get("vbat"),
                rec.get("temp")))
        conn.commit()
        return c.rowcount
    except Exception:
        conn.rollback()
        raise
    finally:
        conn.close()

def last_t(unit):
    """Latest stored t (us) of this unit, or None if nothing stored."""
    conn = _connect()
    try:
        c = conn.cursor()
        c.execute("SELECT MAX(t) FROM data WHERE sheep=%s", (unit,))
        row = c.fetchone()
        return row[0]      # MAX is NULL when the unit is unknown
    finally:
        conn.close()

def status_slow():
    """One row per sheep. Battery voltage is read from the 10th-newest
    record: the newest sample is taken with the WiFi radio active,
    which sags the cell voltage; the idle reading is the stable one."""
    conn = _connect()
    try:
        c = conn.cursor()
        c.execute("""
            SELECT s.name, s.fw, s.last_seen,
                   (SELECT MAX(t) FROM data WHERE sheep=s.name) AS last_t,
                   (SELECT vbat FROM data WHERE sheep=s.name
                    ORDER BY t DESC LIMIT 1 OFFSET 10) AS vbat
            FROM sheep s""")
        return c.fetchall()
    finally:
        conn.close()

def status():
    """One row per sheep: (name, fw, last_seen, last_t, vbat).
    Battery voltage from the 10th-newest record (idle reading),
    see the wifi-sag note."""
    conn = _connect()
    try:
        c = conn.cursor()
        c.execute("SELECT name, fw, last_seen FROM sheep")
        rows = c.fetchall()
        out = []
        for name, fw, last_seen in rows:
            c.execute("SELECT MAX(t) FROM data WHERE sheep=%s", (name,))
            last_t = c.fetchone()[0]
            c.execute("""SELECT vbat FROM data
                         WHERE sheep=%s ORDER BY t DESC
                         LIMIT 1 OFFSET 10""", (name,))
            row = c.fetchone()
            vbat = row[0] if row is not None else None
            out.append((name, fw, last_seen, last_t, vbat))
        return out
    finally:
        conn.close()

def columns(unit, since_s=None, until_s=None, cols=None):
    """Read full measurement rows for one sheep as a map of arrays.

    Returns {"t": [...], "magx": [...], ...} with every column an
    equal-length list, oldest record first. Missing values are None.
    since_s/until_s: optional unix-second bounds on the range.
    cols: optional list of column names to fetch (default: all)."""
    if cols is None:
        cols = ["t", "magx", "magy", "magz",
                "accx", "accy", "accz",
                "rotx", "roty", "rotz",
                "vbat", "temp"]
    col_sql = ", ".join(cols)          # column names come from our own
                                        # list, never from user input
    t_from = int(since_s * 1_000_000) if since_s is not None else 0
    t_to = int(until_s * 1_000_000) if until_s is not None else (1 << 62)

    out = {}
    for name in cols:
        out[name] = []

    conn = _connect()
    try:
        c = conn.cursor(SSCursor)
        c.execute(f"""SELECT {col_sql} FROM data
                      WHERE sheep=%s AND t >= %s AND t <= %s
                      ORDER BY t ASC""",
                  (unit, t_from, t_to))
        while True:
            row = c.fetchone()
            if row is None:
                break
            for i in range(len(cols)):
                out[cols[i]].append(row[i])
        return out
    finally:
        conn.close()

def alarms(sheep=None, hours=24, now=None):
    now =  int(now or time.time())
    since = now - hours * 3600
    conn = _connect()
    sql = """
        SELECT *
        FROM alarm
        WHERE time_reset IS NULL
        OR (time_reset >= %s AND time_reset <= %s)
        ORDER BY time_on DESC
        """
    params = [since, now]
    if sheep is not None:
        sql += " AND sheep = %s"
        params.append(sheep)

    cur = conn.cursor()
    cur.execute(sql, params)
    return cur.fetchall()
    
def alarm_ack(id, now=None):
    now = int(now or time.time())
    conn = _connect()
    cur = conn.cursor()
    sql = "UPDATE alarm SET time_ack = %s WHERE id = %s AND time_ack IS NULL"
    cur.execute(sql, [now, id])
    conn.commit()
    count = cur.rowcount
    cur.close()
    return count

def alarm_reset(id):
    return

if __name__ == '__main__':
    al = alarms()
    for a in al:
        print(a)

    print(alarm_ack(1))

    al = alarms()
    for a in al:
        print(a)


