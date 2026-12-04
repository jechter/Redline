#!/usr/bin/env python3
"""Mac-local TCP preview through System's nested Docker, without Tailscale.

Run on the physical host with its local Docker Desktop CLI, NOT in a workspace.
This forwards the game only; it does not change AgentsInTheCloud's UI ingress.
"""
import argparse
import socketserver
import subprocess
import threading

# Executed in the workspace. No packages, filesystem changes or shell expansion.
BRIDGE = r'''
import os, socket, sys, threading
with socket.create_connection(("127.0.0.1", int(sys.argv[1])), timeout=10) as upstream:
    upstream.settimeout(None)
    def send():
        try:
            while True:
                data = os.read(0, 65536)
                if not data:
                    break
                upstream.sendall(data)
        except OSError:
            pass
        finally:
            try:
                upstream.shutdown(socket.SHUT_WR)
            except OSError:
                pass
    threading.Thread(target=send, daemon=True).start()
    while True:
        data = upstream.recv(65536)
        if not data:
            break
        sys.stdout.buffer.write(data)
        sys.stdout.buffer.flush()
'''


def bridge_command(workspace, system, target_port, docker='docker'):
    return [docker, 'exec', '-i', system, 'docker', 'exec', '-i', workspace,
            'python3', '-u', '-c', BRIDGE, str(target_port)]


class PreviewServer(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True

    def __init__(self, address, command):
        self.command = command
        self.children = set()
        self.lock = threading.Lock()
        self.stopping = False
        super().__init__(address, PreviewConnection)

    def server_close(self):
        with self.lock:
            self.stopping = True
            children = list(self.children)
        for child in children:
            if child.poll() is None:
                child.terminate()
        for child in children:
            try:
                child.wait(timeout=3)
            except subprocess.TimeoutExpired:
                child.kill()
        super().server_close()


class PreviewConnection(socketserver.BaseRequestHandler):
    def handle(self):
        server = self.server
        try:
            # A socket is full-duplex: request bytes go to stdin, response bytes
            # come from stdout. Never use -t: PTY conversion corrupts binary data.
            with server.lock:
                if server.stopping:
                    return
                child = subprocess.Popen(server.command, stdin=self.request,
                                         stdout=self.request)
                server.children.add(child)
            try:
                child.wait()
            finally:
                with server.lock:
                    server.children.discard(child)
        except OSError as error:
            print('Preview connection failed:', error, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--workspace', required=True,
                        help='Inner workspace container name or ID')
    parser.add_argument('--system', default='agents-in-the-cloud-system')
    parser.add_argument('--port', type=int, default=8081,
                        help='Mac loopback listening port (default: 8081)')
    parser.add_argument('--target-port', type=int, default=8080,
                        help='Existing game server port inside workspace')
    args = parser.parse_args()
    if not (1024 <= args.port <= 65535 and 1 <= args.target_port <= 65535):
        parser.error('Listening port must be 1024–65535; target port 1–65535')
    # Fail before listening if the selected local Docker context cannot reach it.
    subprocess.run(['docker', 'exec', args.system, 'docker', 'exec',
                    args.workspace, 'python3', '-c',
                    'import socket; socket.create_connection(("127.0.0.1", '
                    + str(args.target_port) + '), timeout=5).close()'], check=True)
    command = bridge_command(args.workspace, args.system, args.target_port)
    with PreviewServer(('127.0.0.1', args.port), command) as server:
        print('Local game preview: http://127.0.0.1:%s/' % args.port, flush=True)
        print('Uses the current Docker context; it must point to local Docker Desktop.',
              flush=True)
        print('Live workspace files; no Tailscale hop. Ctrl+C stops forwarding.', flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == '__main__':
    main()
