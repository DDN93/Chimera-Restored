"""Exercise map_manager_queue_test --signed-feed using a temporary TLS publisher."""
import argparse
import os
import shutil
from pathlib import Path
import subprocess
import tempfile
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runner", type=Path)
    parser.add_argument("signed_bundle", type=Path)
    parser.add_argument("--openssl", default="openssl")
    args = parser.parse_args()
    fixture = Path(__file__).resolve().with_name("serve-fixture.mjs")
    hidden = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    with tempfile.TemporaryDirectory(prefix="chimera-collections-worker-") as temp:
        base = Path(temp)
        cert, key = base / "server.crt", base / "server.key"
        subprocess.run([args.openssl, "req", "-x509", "-newkey", "rsa:2048", "-nodes",
                        "-subj", "/CN=127.0.0.1", "-days", "1", "-sha256",
                        "-addext", "subjectAltName=IP:127.0.0.1",
                        "-keyout", str(key), "-out", str(cert)], check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, creationflags=hidden)
        feed, ready = base / "web.signed", base / "ready"
        env = dict(os.environ, CHIMERA_COLLECTIONS_LOOPBACK_CA=str(cert))
        proc = subprocess.Popen(["node", str(fixture), str(cert), str(key), str(feed), str(ready)],
                                creationflags=hidden)
        try:
            for _ in range(100):
                if ready.is_file() and ready.stat().st_size:
                    break
                if proc.poll() is not None:
                    raise RuntimeError("HTTPS fixture exited before opening port")
                time.sleep(0.05)
            endpoint = ready.read_text(encoding="utf-8").strip()
            runner, bundle = str(args.runner.resolve()), args.signed_bundle.resolve()
            first = base / "test-client"
            client = subprocess.Popen([runner, "--signed-feed", str(first), str(bundle), str(feed), endpoint],
                                      env=env, creationflags=hidden, stdout=subprocess.PIPE,
                                      stderr=subprocess.STDOUT, text=True)
            try:
                for _ in range(160):
                    if (first / "first-client-offline").exists() or client.poll() is not None:
                        break
                    time.sleep(0.05)
                if not (first / "first-client-offline").exists():
                    raise RuntimeError("First client did not reach the offline test")
                shutil.copyfile(bundle, feed)
                second = subprocess.run([runner, "--receive-shared-feed", str(base / "second-client"),
                                         str(first / "profile"), endpoint], stdout=subprocess.PIPE,
                                        stderr=subprocess.STDOUT, text=True, timeout=15, env=env, creationflags=hidden)
                print(second.stdout, end="")
                second.check_returncode()
                feed.unlink()
                (first / "second-client-finished").write_text("done")
                stdout, _ = client.communicate(timeout=75)
                print(stdout, end="")
                if client.returncode:
                    raise RuntimeError(f"First client failed with exit code {client.returncode}")
            finally:
                if client.poll() is None:
                    client.terminate()
                    client.wait(timeout=10)
            for line in (first / "profile/map_collections_update.log").read_text().splitlines():
                print(line)
        finally:
            proc.terminate()
            proc.wait(timeout=10)


if __name__ == "__main__":
    main()
