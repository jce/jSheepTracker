#!/bin/python3
from http.server import HTTPServer, BaseHTTPRequestHandler
from urllib.parse import urlparse, unquote
import json, os, time
import esp_app_desc
import dbrw

LATE_S = 930
CRIT_S = 1860

to_json = False
to_db = True

class JSTServer(HTTPServer):
    def __init__(self, addr, handler, db):
        super().__init__(addr, handler)
        self.db = db

def read_latest_fw():
    try:
        fw = esp_app_desc.fw_version_from_image("fw/update.bin")
        fw["file"] = "fw/update.bin"
        #print(fw)
        return fw
        #with open("fw/latest.json") as f:
        #    return json.load(f)
    except (OSError, ValueError):
        return None

class handler(BaseHTTPRequestHandler):
    timeout = 30

#    def handle_one_request(self):
#        try:
#            super().handle_one_request()
#        except TimeoutError:
#            self.close_connection = True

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
            if to_json:
                for uid, u in self.server.db["sheep"].items():
                    age = now - u["last_seen"]
                    color = "green" if age < LATE_S else ("orange" if age < CRIT_S else "red")
                    rows.append(
                        f"<tr><td>{uid}</td>"
                        f"<td style='color:{color}'>{int(age)}s geleden</td>"
                        f"<td>{u['data'][-20]['vbat'] / 1000:.3f} V</td>"
                        f"<td>{u.get('fw', '?')}</td></tr>"
                    )
            elif to_db:
                for uid, fw, last_seen, last_record, vbat in dbrw.status():
                    age = now - last_seen.timestamp()
                    color = "green" if age < LATE_S else ("orange" if age < CRIT_S else "red")
                    rows.append(
                        f"<tr><td>{uid}</td>"
                        f"<td style='color:{color}'>{int(age)}s geleden</td>"
                        f"<td>{vbat / 1000:.3f} V</td>"
                        f"<td>{fw}</td></tr>"
                    )

            # Else: ERROR!
            html = ("<html><body><table border=1 cellpadding=6>"
                    "<tr><th>schaap</th><th>laatste data</th><th>vbat</th><th>fw</th></tr>"
                    + "".join(rows) + "</table></body></html>")
            self.wfile.write(html.encode()) 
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

        if to_json:
            if not "sheep" in db:
                db["sheep"] = {}
            if not sheep in db["sheep"]:
                db["sheep"][sheep] = {}
                db["sheep"][sheep]["data"] = []
            s = db["sheep"][sheep]
            s["data"].extend(recs)
            s["last_seen"] = time.time()
            s["fw"] = data.get('fw', '?')
            print(f'New records: {len(recs)}, Total records for {sheep}: {len(db["sheep"][sheep]["data"])}')        

        if to_db:
            dbrw.write(sheep, recs, data.get('fw', '?'), time.time())


        #day = time.strftime('%Y-%m-%d')
        #with open(f'data/jst_{day}.jsonl', 'a') as f:
        #    for r in recs:
        #        f.write(json.dumps(r) + '\n')

        fw = read_latest_fw()
        resp = {'server_time':time.time()}
        if (fw) and 'version' in fw and 'file' in fw:
            resp['fw'] = fw['version']
            resp['fw_file'] = fw['file']
        self._send_json(200, resp)
        #print(data)

if __name__ == '__main__':
    db = {}
    if to_json:
        try:
            with open("db.json") as f:
                db = json.load(f)
        except FileNotFoundError:
            pass

    server = JSTServer(('', 8001), handler, db)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print('Shutting down...')
    finally:
        server.server_close()
        
        if to_json:
            with open("db.json.tmp", "w") as f:
                json.dump(db, f, indent=2)
                f.flush()
                os.fsync(f.fileno())
            os.replace("db.json.tmp", "db.json")




