#!/usr/bin/env python3
"""Small local-only Unix socket gateway: allow only an exact model via /v1/chat/completions."""
import argparse
import http.client
import json
import os
import socketserver
from http.server import BaseHTTPRequestHandler
from pathlib import Path

class Server(socketserver.ThreadingMixIn, socketserver.UnixStreamServer):
    daemon_threads = True
    allow_reuse_address = True

class Handler(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def log_message(self, fmt, *args):
        pass
    def reply(self, status, message):
        blob = json.dumps({'error': message}).encode()
        self.send_response(status)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(blob)))
        self.end_headers(); self.wfile.write(blob)
    def do_GET(self):
        if self.path != '/v1/models':
            return self.reply(403, 'path denied')
        data = json.dumps({'object':'list','data':[{'id':self.server.model,'object':'model','owned_by':'local'}]}).encode()
        self.send_response(200)
        self.send_header('Content-Type','application/json')
        self.send_header('Content-Length',str(len(data)))
        self.end_headers(); self.wfile.write(data)
    def do_POST(self):
        if self.path != '/v1/chat/completions':
            return self.reply(403, 'path denied')
        try:
            count = int(self.headers.get('Content-Length', '0'))
            if not (0 < count <= 2 * 1024 * 1024):
                return self.reply(413, 'request size denied')
            raw = self.rfile.read(count)
            payload = json.loads(raw)
            if not isinstance(payload, dict) or payload.get('model') != self.server.model:
                return self.reply(403,'model denied')
            if len(payload.get('messages', [])) > 60:
                return self.reply(413,'messages denied')
            conn = http.client.HTTPConnection('127.0.0.1', 11434, timeout=600)
            conn.request('POST','/v1/chat/completions',body=raw,headers={
                'Content-Type':'application/json', 'Accept':'text/event-stream'
            })
            resp = conn.getresponse()
            self.send_response(resp.status)
            self.send_header('Content-Type',resp.getheader('Content-Type','application/json'))
            self.send_header('Transfer-Encoding','chunked')
            self.send_header('Cache-Control','no-cache')
            self.end_headers()
            # Streaming: preserve SSE line boundaries and flush each line.
            budget = 32 * 1024 * 1024
            while budget > 0:
                chunk = resp.read1(16384)
                if not chunk: break
                budget -= len(chunk)
                self.wfile.write(('%x\r\n' % len(chunk)).encode()+chunk+b'\r\n')
                self.wfile.flush()
            self.wfile.write(b'0\r\n\r\n'); self.wfile.flush()
            conn.close()
        except (BrokenPipeError, ConnectionResetError):
            pass
        except Exception as exc:
            try: self.reply(502, f'local Ollama unavailable: {type(exc).__name__}')
            except Exception: pass

if __name__ == '__main__':
    p=argparse.ArgumentParser(); p.add_argument('--socket',required=True); p.add_argument('--model',required=True)
    args=p.parse_args()
    path=Path(args.socket)
    if path.exists():
        raise SystemExit('Socket path exists; refusing to overwrite: '+str(path))
    with Server(str(path),Handler) as server:
        server.model=args.model
        os.chmod(path,0o600)
        try: server.serve_forever(poll_interval=0.25)
        finally: path.unlink(missing_ok=True)
