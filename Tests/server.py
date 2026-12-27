"""Check the production IMK launch from another process on an isolated runner."""
import os
from pathlib import Path
import subprocess
import sys
import time

if os.getenv("GITHUB_ACTIONS") != "true" or os.getenv("RUNNER_ENVIRONMENT") != "github-hosted":
    sys.exit("Hosted runners only")

def registered():
    return subprocess.run([sys.argv[1]], check=False, timeout=3).returncode == 0

def wait_for_port(expected, server=None):
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        if server is not None and server.poll() is not None:
            sys.exit(f"IMKServer exited during startup ({server.returncode})")
        if registered() == expected:
            return
        time.sleep(0.1)
    sys.exit(f"IMKServer port check failed (expected registered = {expected})")

for bundle in sys.argv[2:]:
    wait_for_port(False)
    server = subprocess.Popen([str(Path(bundle, "Contents/MacOS/PinYinAnything"))])
    try:
        wait_for_port(True, server)
    finally:
        server.terminate()
        try:
            server.wait(timeout=3)
        except subprocess.TimeoutExpired:
            server.kill()
            server.wait(timeout=3)
    wait_for_port(False)
    print("Verified IMKServer port registration and teardown at", bundle)
