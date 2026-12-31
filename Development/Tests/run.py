#!/usr/bin/env python3
"""Run against an existing native CMake build. Requires Linux and isolated user/network namespaces."""
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

source = Path(__file__).resolve().parents[1]
build = Path(sys.argv[1]).resolve(strict=True)
cases = {
    "FirstCredit": [(mode, str(extra)) for extra in (0, 1, 2, 6)
                    for mode in ("online", "resumed", "advanced", "burst", "twice", "warm")],
    "RelayRecovery": [(mode,) for mode in ("cold", "online", "offline", "restart")],
}


def test(case):
    executable, args = case
    with TemporaryDirectory() as tmp:
        subprocess.run(
            ["unshare", "-Urn", "--", "sh", "-ec", 'ip link set lo up; exec "$@"',
             "_", executable, *args], cwd=tmp, check=True, timeout=30,
            env=dict(os.environ, HOME=tmp, XDG_CONFIG_HOME=tmp + "/cfg"),
            stdout=subprocess.DEVNULL)
        print(executable.name, *args, "OK", flush=True)


with TemporaryDirectory() as out:
    jobs = []
    for name, modes in cases.items():
        target = Path(out) / name
        subprocess.run([
            os.environ.get("CXX", "c++"), "-std=c++20", "-I.", "-IRelic", "-IRelic/Core",
            "Tests/" + name + ".cpp", "-Wl,--start-group", build / "libRelicIdentity.a",
            build / "libLensCells.a", build / "libRelicHex.a", build / "Core/libCore.a",
            "-Wl,--end-group", "-lcrypto", "-lsodium", "-lpthread", "-o", target,
        ], cwd=source, check=True)
        jobs.extend((target, args) for args in modes)
    with ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(test, jobs))
