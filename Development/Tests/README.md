# First-credit regression tests

With a native Linux build of Development and the OpenSSL and libsodium development packages installed, run:

```sh
python3 Development/Tests/run.py /path/to/cmake-build
```

Use a Linux host with Python 3, unprivileged user and network namespaces, util-linux and iproute2. The runner creates a fresh temporary profile and loopback-only network for each case. It never connects to a live Scribe.

FirstCredit uses the Android session's saved-Scribe foreground path. It covers unknown and established recipients, offline delivery, rapid transfers, multiple reservations, memo rejection before signing, duplicate Sync and the first spend. RelayRecovery separates the issuer from the Scribe and forces the heartbeat deadline after a relay restart. The sender must not be debited twice. It checks rejection of an unknown return address before adding the payer and verifying the return.
