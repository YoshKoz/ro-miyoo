#!/usr/bin/env python3
"""Tiny allowlisted, localhost-only Ollama HTTP->Unix gateway for an offline container.
Not an authentication service. Unix socket permissions and Podman mounts are security boundaries.
"""
import argparse
import http.client
import os
import socket
import socketserver
import http.server
from pathlib import Path

ALLOW = {('GET','/api/tags'), ('POST','/api/chat'), ('POST','/api/show')}
MAX_BODY = 8 * 1024 * 1024

class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def do_GET(self): self.forward()
    def do_POST(self): self.forward()
    def do_PUT(self): self.send_error(403)
    def do_DELETE(self): self.send_error(403)
    def forward(self):
        if (self.command, self.path) not in ALLOW:
            self.send_error(403, 'Endpoint not allowed')
            return
        if self.headers.get('Transfer-Encoding'):
            self.send_error(411, 'Chunked request not supported')
            return
        rawlen = self.headers.get('Content-Length', '0')
        try: count = int(rawlen)
        except ValueError:
            self.send_error(400)
            return
        if count < 0 or count > MAX_BODY:
            self.send_error(413, 'Request size limit')
            return
        if self.command == 'POST' and count == 0:
            self.send_error(411)
            return
        payload = self.rfile.read(count) if count else None
        upstream = http.client.HTTPConnection('127.0.0.1', self.server.ollama_port, timeout=600)
        try:
            upstream.request(self.command, self.path, body=payload,
                             headers={'Content-Type': 'application/json', 'Accept': 'application/json',
                                      'Connection': 'close'})
            response = upstream.getresponse()
            self.send_response(response.status)
            self.send_header('Content-Type', response.getheader('Content-Type', 'application/json'))
            self.send_header('Transfer-Encoding', 'chunked')
            self.send_header('Connection', 'close')
            self.end_headers()
            while True:
                chunk = response.read1(65536)
                if not chunk: break
                self.wfile.write(('%x\r\n' % len(chunk)).encode() + chunk + b'\r\n')
                self.wfile.flush()
            self.wfile.write(b'0\r\n\r\n')
        except (BrokenPipeError, ConnectionResetError):
            pass
        except Exception as e:
            print('gateway upstream failure:', type(e).__name__, str(e), flush=True)
            # Connection is already potentially partially written. Do not retry a model call.
        finally:
            upstream.close()
            self.close_connection = True
    def log_message(self, fmt, *args):
        # Never log model prompts or response body.
        print('gateway: ' + fmt % args, flush=True)

class Server(socketserver.ThreadingMixIn, socketserver.UnixStreamServer):
    daemon_threads = True
    allow_reuse_address = True


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--socket', required=True)
    p.add_argument('--port', type=int, default=11434)
    a = p.parse_args()
    path = Path(a.socket).resolve()
    if not path.parent.is_dir(): p.error('socket directory not found')
    if path.exists(): p.error('socket path exists: refuse to delete an existing socket')
    if os.stat(path.parent).st_mode & 0o077: p.error('socket directory must be mode 0700')
    old = os.umask(0o177)
    try:
        with Server(str(path), Handler) as server:
            server.ollama_port = a.port
            print(f'Allowlisted gateway listening on {path} (Ollama 127.0.0.1:{a.port})', flush=True)
            server.serve_forever()
    finally:
        os.umask(old)
        if path.exists() and path.is_socket(): path.unlink()

if __name__ == '__main__': main()
