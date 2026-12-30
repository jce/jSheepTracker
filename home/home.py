#!/bin/python3
from http.server import HTTPServer, BaseHTTPRequestHandler
from urllib.parse import urlparse, unquote, quote
from html import escape
import json, os, time, threading, queue
import esp_app_desc
import dbrw, home_graph

LATE_S = 930
CRIT_S = 1860
INTERVAL = 300

stop_event = threading.Event()

def interpreter_worker():
    while not stop_event.is_set():
        # Do the work
        #try:
        home_graph.plot_sheep_graphs()
        #    print("Work work work")
        #    pass
        #except Exception:
        #    pass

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
                    f"<tr><td>{escape(uid_text)}</td>"
                    f"<td style='color:{color}'>{int(age)}s ago</td>"
                    f"<td style='color:{colorb}'>{vbat / 1000:.3f}</td>"
                    f"<td style='color:{colorfw}'>{escape(str(fw))}</td>"
                    f"<td style='padding:0px'>{graph}</td></tr>"
                )

            html = ("<html><head><meta http-equiv='refresh' content='60'></head><body><table border=1 cellpadding=6>"
                    "<tr><th>sheep</th><th>last data</th><th>vbat [V]</th><th>firmware</th><th>graph</th></tr>"
                    + "".join(rows) + "</table></body></html>")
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
        path = urlparse(self.path).path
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




