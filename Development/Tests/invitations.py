#!/usr/bin/env python3
"""Check first-payment attachments, text, and relay recovery on isolated Linux loopback."""
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

source = Path(__file__).resolve().parents[1]
build = Path(sys.argv[1]).resolve(strict=True)
cases = {
    "Facets": [()], "Send": [()], "Sender": [()],
    "Receive": [(mode,) for mode in ("online", "late", "rotated")],
    "Memo": [(mode,) for mode in ("online", "late", "twice", "rotated", "blank")],
    "RelayRecovery": [(mode,) for mode in ("cold", "online", "offline", "restart")],
}


def run(case):
    exe, args = case
    with TemporaryDirectory() as home:
        subprocess.run([
            "unshare", "-Urn", "--", "sh", "-ec",
            'ip link set lo up; ip addr add 192.0.2.1/32 dev lo; '
            'test "$(ip -o link | wc -l)" -eq 1; exec "$@"', "_", exe, *args,
        ], cwd=home, env=dict(os.environ, HOME=home, XDG_CONFIG_HOME=home + "/cfg"),
           stdout=subprocess.DEVNULL, check=True, timeout=35)
        print(exe.name, *args, "OK", flush=True)


with TemporaryDirectory() as out:
    jobs = []
    for name, modes in cases.items():
        exe = Path(out) / name
        subprocess.run([
            os.environ.get("CXX", "c++"), "-std=c++20", "-I.", "-IRelic", "-IRelic/Core",
            "Tests/" + name + ".cpp", "-Wl,--start-group", build / "libRelicIdentity.a",
            build / "libLensCells.a", build / "libRelicHex.a", build / "Core/libCore.a",
            "-Wl,--end-group", "-lcrypto", "-lsodium", "-lpthread", "-o", exe,
        ], cwd=source, check=True)
        jobs.extend((exe, args) for args in modes)
    with ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(run, jobs))
