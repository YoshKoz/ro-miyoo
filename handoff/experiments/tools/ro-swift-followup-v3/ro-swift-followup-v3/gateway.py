#!/usr/bin/env python3
"""Local allowlisted Unix-socket relay for benchmark model calls."""
import argparse
import http.client
import http.server
import json
import os
import socketserver
from pathlib import Path

MODELS = set()
class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def log_message(self, fmt, *args):
        pass
    def reply(self, code, message):
        blob = json.dumps({'error': message}).encode()
        self.send_response(code)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(blob)))
        self.send_header('Connection', 'close')
        self.end_headers(); self.wfile.write(blob); self.close_connection = True
    def do_GET(self):
        if self.path != '/api/tags':
            return self.reply(403, 'endpoint denied')
        self.forward(None)
    def do_POST(self):
        if self.path not in ('/api/chat', '/api/show'):
            return self.reply(403, 'endpoint denied')
        if self.headers.get('Transfer-Encoding'):
            return self.reply(411, 'chunked input unsupported')
        try: count = int(self.headers.get('Content-Length', '0'))
        except ValueError: return self.reply(400, 'bad content length')
        if not (0 < count <= 2 * 1024 * 1024):
            return self.reply(413, 'request limit')
        body = self.rfile.read(count)
        try: payload = json.loads(body)
        except (ValueError, UnicodeDecodeError): return self.reply(400, 'invalid JSON')
        if not isinstance(payload, dict) or payload.get('model', payload.get('name')) not in MODELS:
            return self.reply(403, 'model denied')
        if self.path == '/api/chat' and (not isinstance(payload.get('messages'), list) or len(payload['messages']) > 80):
            return self.reply(413, 'message count denied')
        self.forward(body)
    def forward(self, body):
        try:
            connection = http.client.HTTPConnection('127.0.0.1', 11434, timeout=300)
            connection.request(self.command, self.path, body=body,
               headers={'Content-Type':'application/json','Connection':'close'})
            response = connection.getresponse()
            self.send_response(response.status)
            self.send_header('Content-Type', response.getheader('Content-Type','application/json'))
            self.send_header('Transfer-Encoding', 'chunked')
            self.send_header('Connection', 'close')
            self.end_headers()
            budget = 32 * 1024 * 1024
            while budget > 0:
                chunk = response.read1(min(16384, budget))
                if not chunk: break
                self.wfile.write(('%x\r\n' % len(chunk)).encode() + chunk + b'\r\n')
                self.wfile.flush()
                budget -= len(chunk)
            self.wfile.write(b'0\r\n\r\n'); self.wfile.flush()
            connection.close()
        except (BrokenPipeError, ConnectionResetError, TimeoutError, OSError):
            pass
        finally:
            self.close_connection = True
class Server(socketserver.ThreadingMixIn, socketserver.UnixStreamServer):
    daemon_threads = True
if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('--socket',required=True)
    p.add_argument('--allow-model',action='append',required=True)
    args = p.parse_args()
    MODELS.update(args.allow_model)
    path = Path(args.socket)
    if path.exists(): raise SystemExit('refusing existing socket: '+str(path))
    if path.parent.stat().st_mode & 0o077: raise SystemExit('socket dir must be mode 0700')
    old = os.umask(0o177)
    try:
        with Server(str(path),Handler) as server:
            server.serve_forever(poll_interval=0.25)
    finally:
        os.umask(old)
        if path.exists() and path.is_socket(): path.unlink()
