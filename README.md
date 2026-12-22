# Mowsie

Mowsie is an experimental peer-to-peer application for exchanging messages
and test value. Each peer maintains its own state and evaluates the evidence
it receives. No central server decides which transfers a peer accepts.

| Start here | What it does |
| --- | --- |
| **[C++ Observer](Observer/) · 0.4.0** | The active Linux implementation. Build from this repository’s root to run the terminal interface and [Relic](Relic/) engine. |
| **[APK Observer](APK-Observer/) · Android demo** | A separate Kotlin interface prototype. Its transfers are simulated. It does **not** connect to C++ peers. |

The Android package’s `1.0` is its own historical version label, not a Mowsie
network release. Do not share identities, profiles or recovery words between
these implementations.

**Use a fresh profile and test data only.** This is research software, not a
wallet for real funds. No live peer addresses are bundled. To see peers
interact without joining a network, build the C++ application and run the
[local demo](#try-the-local-demo).

## Build and test on Linux

Use a C++20 compiler, CMake 3.20 or newer, OpenSSL 3 (Crypto), and libsodium.
Install the development headers as well as the libraries. GTK 4 and pkg-config
are optional for the desktop clipboard helper.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
./Mowsie.sh --help
```

## Try the local demo

```sh
./Demo/Demo.sh
```

The demo starts local peers with a disposable profile in a separate network
namespace. It needs Linux user namespaces, `unshare`, and `ip` from iproute2.
Press **Enter** at the demo secret prompt. The demo stops rather than falling back
to the host network if it cannot create the namespace.

## Run C++ Observer

For a disposable local session, use a new profile directory outside the checkout:

```sh
export XDG_CONFIG_HOME="$(mktemp -d)"
./Mowsie.sh --bind 127.0.0.1 --listen 42424
```

This directory is temporary. Keep it private and do not rely on it for persistent storage. Without an override,
profiles normally live in `~/.config/Observer`. This version uses `port`,
`origins`, and `relayBytesPerSecond` in `Dex.conf`. A zero relay limit means
unlimited. Earlier setting names are not migrated. Without `--bind`, Observer
listens on all IPv4 interfaces.

On the top row, use **Left/Right** to select Prism, Relic, or Focus. With
**Relic** selected, **Enter** opens Trace. It shows local traffic, peer
endpoints, and relay rates. **Esc** backs out. Keep Trace output private.

To join a test network, copy `Invoke` to `Invoke.local`, set a
`Bootstrap:IPv4:port` line under `[Scribes]` to a known peer, and set
`MOWSIE_INVOKE` to the full path to that file **before creating the profile**.
Use a bind address reachable by your test peers. Do not commit a live seed,
a profile, or recovery words.

## Source map

| Directory | Responsibility |
| --- | --- |
| [Observer](Observer/) | C++ terminal interface, session and controls |
| [Relic/Shell](Relic/Shell/) | UDP, routing, reassembly and the Prism peer view |
| [Relic/Inlay](Relic/Inlay/) | Local identity, storage and lifecycle |
| [Relic/Core](Relic/Core/) | Field state, validation and economic transitions |
| [Demo](Demo/) | Local demo and regression checks |
| [APK-Observer](APK-Observer/) | Standalone Kotlin prototype, Gradle project, artwork and demo APK |

## License

Mowsie is licensed under the [Apache License, Version 2.0](LICENSE).
See [third-party notices](THIRD_PARTY.md) for the bundled English word list.
