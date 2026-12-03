#!/usr/bin/env python3
import http.server, json, os, socket, subprocess, sys, tempfile, threading, time, unittest
from pathlib import Path

class FakeOllama(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        data = json.dumps({'models':[{'name':'qwen2.5-coder:14b'}]}).encode()
        self.send_response(200)
        self.send_header('Content-Type','application/json')
        self.send_header('Content-Length', str(len(data)))
        self.end_headers(); self.wfile.write(data)
    def do_POST(self):
        data = json.dumps({'message':{'content':'ready'},'done':True}).encode()
        self.send_response(200)
        self.send_header('Content-Type','application/json')
        self.send_header('Content-Length',str(len(data)))
        self.end_headers(); self.wfile.write(data)
    def log_message(self, *args): pass

class GatewayTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory()
        os.chmod(cls.tmp.name,0o700)
        cls.sock=Path(cls.tmp.name)/'llm.sock'
        cls.http=http.server.ThreadingHTTPServer(('127.0.0.1',0), FakeOllama)
        cls.t=threading.Thread(target=cls.http.serve_forever,daemon=True);cls.t.start()
        cls.p=subprocess.Popen([sys.executable,'gateway.py','--socket',str(cls.sock),'--port',str(cls.http.server_port)],stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
        for _ in range(50):
            if cls.sock.exists():break
            time.sleep(.05)
        else: raise RuntimeError('gateway never started')
    @classmethod
    def tearDownClass(cls):
        cls.p.terminate();cls.p.wait(timeout=5)
        cls.http.shutdown();cls.tmp.cleanup()
    def talk(self, method, path, body=b''):
        conn=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM);conn.connect(str(self.sock))
        req=f'{method} {path} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\nContent-Type: application/json\r\nContent-Length: {len(body)}\r\n\r\n'.encode() + body
        conn.sendall(req)
        response=b''
        while data:=conn.recv(65536):response+=data
        conn.close()
        return response.split(b'\r\n',1)[0],response
    def test_allowed_tag(self):
        code,resp=self.talk('GET','/api/tags')
        self.assertIn(b'200',code);self.assertIn(b'qwen2.5-coder',resp)
    def test_allowed_chat(self):
        code,resp=self.talk('POST','/api/chat',b'{"model":"qwen2.5-coder:14b"}')
        self.assertIn(b'200',code);self.assertIn(b'ready',resp)
    def test_block_pull(self):
        code,_=self.talk('POST','/api/pull',b'{"model":"hijack"}')
        self.assertIn(b'403',code)
    def test_block_delete(self):
        code,_=self.talk('DELETE','/api/delete',b'{"model":"qwen"}')
        self.assertIn(b'403',code)
    def test_no_path_traversal(self):
        code,_=self.talk('POST','/api/chat/../pull',b'{"model":"bad"}')
        self.assertIn(b'403',code)
if __name__=='__main__':unittest.main()
