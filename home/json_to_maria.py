#!/usr/bin/env python3
# Migrate old db.json to MariaDB.

import json, os, sys, time, pymysql
from datetime import datetime, timezone
import secret

CHUNCK = 10000

INSERT_SQL = (  "INSERT IGNORE INTO data "    
                "(sheep, t, magx, magy, magz, accx, accy, accz, rotx, roty, rotz, vbat, temp) "    
                "VALUES (%s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s)")

def main():
    if len(sys.argv) < 2:
        print(f"usage {sys.argv[0]} <db.json>") 
        exit()
    db_json = json.load(open(sys.argv[1]))
    conn = pymysql.connect(host=secret.dbhost, user=secret.dbuser, password=secret.dbpass, database=secret.dbname, autocommit=False)
    try:
        with conn.cursor() as c:
            for name, u in db_json["sheep"].items():
                c.execute("""INSERT INTO sheep (name, fw) VALUES (%s, %s) ON DUPLICATE KEY UPDATE fw=VALUES(fw)""", (name, u.get("fw")))        
            conn.commit()
            total = 0
            for name, u in db_json["sheep"].items():
                data = u["data"]
                n = len(data)
                done = 0
                for i in range(0, n, CHUNCK):
                    rows = []
                    sl = data[i:i+CHUNCK]
                    for rec in sl:
                        rows.append((name, rec["t"],                          
                            rec["magx"], rec["magy"], rec["magz"],
                            rec["accx"], rec["accy"], rec["accz"],
                            rec["rotx"], rec["roty"], rec["rotz"],
                            rec.get("vbat"),
                            rec.get("temp")))
                    c.executemany(INSERT_SQL, rows)                   
                    conn.commit()
                    done = min(i+CHUNCK, n)
                    print(f"\r{name}: {done}/{n}", end="", flush=True)
                total += n
                print()
        print(f"done: {total} records offered")
    except Exception:
        conn.rollback()
        raise
    finally:
        conn.close()

if __name__ == "__main__":
    main()
