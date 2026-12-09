#!/bin/python3
from http.server import HTTPServer, BaseHTTPRequestHandler
from urllib.parse import urlparse, unquote
import json, os, time

def read_latest():
    try:
        with open("fw/latest.json") as f:
            return json.load(f)
    except (OSError, ValueError):
        return None

class handler(BaseHTTPRequestHandler):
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
            self._send_json(200, {'ok':True, 'units': {} })
            return

        if url.path == '/fw/latest.json':
            fw = read_latest()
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
        data = self.rfile.read(n)

        print(data)

        recs = json.loads(data).get('records', [])
        day = time.strftime('%Y-%m-%d')
        with open(f'data/jst_{day}.jsonl', 'a') as f:
            for r in recs:
                f.write(json.dumps(r) + '\n')

        fw = read_latest()
        resp = {'server_time':time.time()}
        if (fw) and 'version' in fw and 'file' in fw:
            resp['fw'] = fw['version']
            resp['fw_file'] = fw['file']
        self._send_json(200, resp)
        print(data)

if __name__ == '__main__':
    server = HTTPServer(('', 8001), handler)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print('Shutting down...')
    finally:
        server.server_close()




