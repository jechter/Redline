# Direct Mac-local preview with Docker Desktop

The built-in AgentsInTheCloud Browser view uses managed ingress. This optional,
manual helper forwards **the game only**, not the AgentsInTheCloud UI, through
the local Docker CLI instead of Tailscale. It serves live workspace output; no
asset snapshot/copy or container recreation is needed.

Requirements: Python 3 and Docker CLI on the Mac; the current Docker context must
point to **local Docker Desktop**. The System container must have its nested
Docker CLI, and Python 3 and the game server must already be running/available
in the workspace. It does not start the game server for you.

For this workspace, run **in the Mac terminal**, not a workspace terminal:

```sh
docker exec agents-in-the-cloud-system \
  docker exec agents-in-the-cloud-d487cff2 \
  cat /work/tools/local_preview.py > /tmp/redline-local-preview.py

python3 /tmp/redline-local-preview.py \
  --workspace agents-in-the-cloud-d487cff2
```

Open **http://127.0.0.1:8081/** in a separate Mac browser tab. Leave that terminal
running; Ctrl+C stops the local forwarder without stopping the workspace or its
existing port-8080 server. If 8081 is occupied, add `--port 8082` and open that
port instead. Use `--target-port` if the existing workspace server changes.

Traffic takes this path:

```text
Mac browser → 127.0.0.1:8081 → local Docker Desktop CLI
  → System's nested Docker CLI → workspace's 127.0.0.1:8080
```

No new image downloads, Docker API exposure, host port publication or container
restarts are required. The listener binds only Mac IPv4 loopback, not the LAN.
Docker exec is binary-safe (no TTY). Each connection uses a short-lived workspace
Python process; this has overhead and is a development convenience, not a
production ingress or zero-overhead benchmark.

**Important:** if the host Docker context points to a remote engine, the path is
not local. Check `docker context show` / `docker context inspect` on the Mac if
uncertain. This helper cannot enforce physical locality from inside a workspace.

The localhost origin has its **own browser saves, plug-ins and asset cache**.
Existing Tailscale-origin data remains untouched but is not automatically copied.
Changing the local port also changes the origin. localhost HTTP is considered a
secure context by browsers for the APIs the single-threaded game currently uses.

Tests exercise binary response/request streaming and active subprocess shutdown:

```sh
python3 tests/test_local_preview.py
```

They substitute the local subprocess launch for the two Docker exec layers;
the actual Mac Docker Desktop path still needs verification on the host.
