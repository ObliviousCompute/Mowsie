# 0.0.4 invitation checks

From the repository root, with the same Linux requirements as below:

```sh
python3 Development/Tests/invitations.py /path/to/cmake-build
```

These 15 cases cover blank and signed first memos, the UTF-8 boundary before signing, Mowsie, Worm and Field Facets, and relay recovery. Each test runs in a temporary network namespace with only loopback. The test address 192.0.2.1 is assigned to that interface inside the namespace.

The 0.0.3 suite below is retained as a compatibility reference. Its FirstCredit assertion that even a short first memo must be refused is intentionally incompatible with 0.0.4. The new suite is separate, not a claim that all historical scenarios passed.

## Historical 0.0.3 first-credit regression tests

With a native Linux build of Development and the OpenSSL and libsodium development packages installed, run:

```sh
python3 Development/Tests/run.py /path/to/cmake-build
```

Use a Linux host with Python 3, unprivileged user and network namespaces, util-linux and iproute2. The runner creates a fresh temporary profile and loopback-only network for each case. It never connects to a live Scribe.

FirstCredit uses the Android session's saved-Scribe foreground path. It covers unknown and established recipients, offline delivery, rapid transfers, multiple reservations, memo rejection before signing, duplicate Sync and the first spend. RelayRecovery separates the issuer from the Scribe and forces the heartbeat deadline after a relay restart. The sender must not be debited twice. It checks rejection of an unknown return address before adding the payer and verifying the return.
