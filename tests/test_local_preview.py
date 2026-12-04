"""Exercise the local forwarder's real subprocess/socket path, without host Docker."""
import http.client
import http.server
import importlib.util
from pathlib import Path
import socket
import subprocess
import sys
import threading
import time
import unittest

spec = importlib.util.spec_from_file_location('local_preview', Path(__file__).resolve().parents[1] / 'tools/local_preview.py')
preview = importlib.util.module_from_spec(spec)
spec.loader.exec_module(preview)
PAYLOAD = bytes(range(256)) * 8192


class HTTP(http.server.BaseHTTPRequestHandler):
    def handle(self):
        try:
            super().handle()
        except (BrokenPipeError, ConnectionResetError):
            pass  # Expected when exercising cancellation.

    def log_message(self, *args):
        pass

    def do_GET(self):
        self.send_response(200)
        self.send_header('Content-Length', str(len(PAYLOAD)))
        self.end_headers()
        self.wfile.write(PAYLOAD)

    def do_POST(self):
        data = self.rfile.read(int(self.headers['Content-Length']))
        self.send_response(200)
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)


class LocalPreview(unittest.TestCase):
    def test_command_is_two_binary_safe_docker_execs(self):
        c = preview.bridge_command('workspace', 'system', 8080)
        self.assertEqual(c[:8], ['docker', 'exec', '-i', 'system', 'docker', 'exec', '-i', 'workspace'])
        self.assertNotIn('-t', c)
        self.assertEqual(c[-1], '8080')

    def test_streams_binary_and_requests_and_stops_cleanly(self):
        with http.server.ThreadingHTTPServer(('127.0.0.1', 0), HTTP) as upstream:
            threading.Thread(target=upstream.serve_forever, daemon=True).start()
            # Substitute only the Docker launch; run the exact workspace bridge.
            command = [sys.executable, '-u', '-c', preview.BRIDGE, str(upstream.server_port)]
            with preview.PreviewServer(('127.0.0.1', 0), command) as server:
                threading.Thread(target=server.serve_forever, daemon=True).start()
                for method, data in [('GET', None), ('POST', PAYLOAD)]:
                    conn = http.client.HTTPConnection(*server.server_address, timeout=15)
                    conn.request(method, '/', body=data)
                    response = conn.getresponse()
                    self.assertEqual(response.status, 200)
                    self.assertEqual(response.read(), PAYLOAD)
                    conn.close()
                # A pending client must not leave the bridge process running.
                client = socket.create_connection(server.server_address)
                client.sendall(b'GET / HTTP/1.0\r\n')
                deadline = time.monotonic() + 5
                while time.monotonic() < deadline:
                    with server.lock:
                        active = any(c.poll() is None for c in server.children)
                    if active:
                        break
                    time.sleep(0.01)
                self.assertTrue(active, 'The bridge child must be active before shutdown')
                server.shutdown()
                server.server_close()
                self.assertTrue(all(c.poll() is not None for c in server.children))
                client.close()
            upstream.shutdown()


if __name__ == '__main__':
    unittest.main()
