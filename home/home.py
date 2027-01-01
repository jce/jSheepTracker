#!/bin/python3
from http.server import HTTPServer, BaseHTTPRequestHandler
from urllib.parse import urlparse, unquote, quote, parse_qs
from html import escape
from datetime import datetime
import json, os, time, threading, queue
import esp_app_desc
import dbrw, home_graph

LATE_S = 930
CRIT_S = 1860
INTERVAL = 300

stop_event = threading.Event()

def lt(ts):
    if ts is None:
        return ""
    # Create a local time string, based on a unix timestamp.
    return datetime.fromtimestamp(ts).strftime("%Y-%m-%d %H:%M:%S")

def interpreter_worker():
    while not stop_event.is_set():
        # Do the work
        home_graph.plot_sheep_graphs()

        # Wait for the remainder of the time
        now = time.monotonic()
        next_run = (int(now / INTERVAL) + 1) * INTERVAL
        stop_event.wait(next_run - now)

class JSTServer(HTTPServer):
    def __init__(self, addr, handler):
        super().__init__(addr, handler)

def read_latest_fw():
    try:
        fw = esp_app_desc.fw_version_from_image("fw/update.bin")
        fw["file"] = "fw/update.bin"
        return fw
    except (OSError, ValueError):
        return None


def reset_unit_alarms(uid_text):
    """Reset getriggerde alarms voor één unit.

    Probeer eerst een expliciete dbrw-API; val anders terug op de bekende
    db-vorm {"units": {id: {...}}}.
    """
    for name in ('reset_alarms', 'clear_alarms', 'ack_alarms', 'reset_alarm'):
        fn = getattr(dbrw, name, None)
        if callable(fn):
            try:
                return bool(fn(uid_text))
            except Exception:
                pass
    db = getattr(dbrw, 'db', None)
    if db is None:
        db = getattr(dbrw, 'DB', None)
    if not isinstance(db, dict):
        return False
    units = db.get('units', db)
    if not isinstance(units, dict):
        return False
    u = units.get(uid_text)
    if not isinstance(u, dict):
        return False
    u['alarms'] = []
    u['alarm'] = False
    u['alarm_active'] = False
    u.pop('alarm_since', None)
    u.pop('last_alarm', None)
    u.pop('last_alarm_text', None)
    for name in ('save', 'flush', 'dirty'):
        fn = getattr(dbrw, name, None)
        if callable(fn):
            try:
                fn()
            except Exception:
                pass
            break
    return True

class handler(BaseHTTPRequestHandler):
    timeout = 30

    def _send_json(self, code, obj):
        body = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _send_file(self, path, mime):
        try:
            with open(path, 'rb') as f:
                data = f.read()
        except OSError:
            self._send_json(404, {'error':'not found'})
            return;
        self.send_response(200)
        self.send_header('Content-Type', mime)
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        url = urlparse(self.path)

        if url.path == '/status':
            self.send_response(200)
            self.send_header("Content-type", "text/html")
            self.end_headers()
            now = time.time()
            rows = []
            latest = read_latest_fw()
            latest_fw = latest.get("version") if latest else ""
            for uid, fw, last_seen, last_record, vbat in dbrw.status():
                uid_text = str(uid)
                age = now - last_seen.timestamp()
                color = "green" if age < LATE_S else ("orange" if age < CRIT_S else "red")
                colorb = "green" if vbat > 3600 else ("orange" if vbat > 3400 else "red")
                colorfw = "green" if fw == latest_fw else "orange"
                graph_url = f"/graphs/{quote(uid_text, safe='')}.png?v={int(last_seen.timestamp())}"
                graph = (   f"<img src='{escape(graph_url, quote=True)}' "
                            f"alt='Graph {escape(uid_text, quote=True)}' "
                            "style='width=600px;max-width:100%;height:auto;' loading='lazy'>")
                rows.append(
                    f"<tr><td>"
                    f"<div>{escape(uid_text)}</div>"
                    f"<div style='color:{color}'>{int(age)}s ago</div>"
                    f"<div style='color:{colorb}'>{vbat / 1000:.3f} V</div>"
                    f"<div style='color:{colorfw}'>{escape(str(fw))}</div>"
                    #f"<div><form method='post' action='/reset_alarms' style='margin:0'><input type='hidden' name='uid' value='{escape(uid_text, quote=True)}'><button type='submit'>reset alarms</button></form></div>"
                    f"</td><td style='padding:0px'>{graph}</td></tr>"
                )

            html = ("<html><head><meta http-equiv='refresh' content='60'></head><body><table border=1 cellpadding=6>"
                    "<tr><th>sheep / data</th><th>graph</th></tr>"
                    + "".join(rows) + "</table>")
            html += "<br>Alarms<br><table border=1 cellpadding=6><tr><th>id</th><th>sheep</th><th>code</th><th>text</th><th>start</th><th>ack</th><th>off</th></tr>"
            for a in dbrw.alarms():
                ackhtml = lt(a[5])
                if a[5] is None:
                    ackhtml =  (f"<form method='post' action='/ack' style='margin:0'>"
                                f"<input type='hidden' name='id' value={escape(str(a[0]), quote=True)}>"
                                f"<button type='submit'>Ack</button></form>" )
                html +=(f"<tr><td>{a[0]}</td><td>{escape(a[1])}</td><td>{escape(a[2])}</td><td>{escape(a[3])}</td>"
                        f"<td>{lt(a[4])}</td><td>{ackhtml}</td><td>{lt(a[6])}</td></tr>")
            html += "</table></body></html>"


            self.wfile.write(html.encode()) 
            return

        if url.path.startswith('/graphs/'):
            name = unquote(url.path[len('/graphs/'):])
            if ('/' in name or '..' in name or name.startswith('.') or not name.endswith('.png')):
                self._send_json(403, {'error':'forbidden'})
                return
            self._send_file("graphs/" + name, 'image/png')
            return

        if url.path == '/fw/latest.json':
            fw = read_latest_fw()
            self._send_json(200, fw if fw else {'error':'no firmware'})
            return

        if url.path.startswith('/fw/'):
            name = unquote(url.path[len('/fw/'):])
            if '/' in name or '..' in name or name.startswith('.'):
                self._send_json(403, {'error':'forbidden'})
                return
            self._send_file("fw/"+ name, 'application/octet-stream')
            return

        self._send_json(404, {'error':'not found', 'path': url.path })

    def do_POST(self):
        url = urlparse(self.path)
        path = url.path
        if path == '/ack':
            n = int(self.headers.get('Content-Length', 0))
            body = self.rfile.read(n).decode('utf-8', 'replace') if n else ''
            qs = parse_qs(body)
            id = (qs.get('id') or [''])[0]
            if not id:
                id = (parse_qs(url.query).get('id') or [''])[0]
            ok = dbrw.alarm_ack(int(id)) if id else False
            print(f'alarm_ack id={id!r} ok={ok}')
            if ok:
                self.send_response(303)
                self.send_header('Location', '/status')
                self.send_header('Content-Length', '0')
                self.end_headers()
            else:
                self._send_json(500, {'error': 'ack_alarms failed', 'id': id})
            return

        if path != '/ingest':
            self._send_json(404, {'error':'Not found'})
            return

        n = int(self.headers.get('Content-Length', 0))
        body = self.rfile.read(n) 
        data = json.loads(body)


        recs = data.get('records', [])
        sheep = data.get('sheep', 'unknown')

        dbrw.write(sheep, recs, data.get('fw', '?'), time.time())

        fw = read_latest_fw()
        resp = {'server_time':time.time()}
        if (fw) and 'version' in fw and 'file' in fw:
            resp['fw'] = fw['version']
            resp['fw_file'] = fw['file']
        self._send_json(200, resp)

if __name__ == '__main__':
    server = JSTServer(('', 8001), handler)
    worker = threading.Thread(target=interpreter_worker, name="interpreter", daemon=True)
    worker.start()

    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print('Shutting down...')
    finally:
        stop_event.set()
        worker.join(timeout=5)
        server.server_close()




