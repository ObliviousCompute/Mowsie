# 🐭 Mowsie 🐭

***Chat in a Worm. Send Salt in a Field.***

**Mowsie** is a peer-to-peer messenger built on [**`Oblivious Compute`**](https://github.com/ObliviousCompute/ObliviousCompute). Each peer decides which transfers to accept. **Salt is a test currency.**

---

## 🐧 Linux · 0.4.5 🐧

You’ll need a C++20 compiler, CMake 3.20+, and the development files for OpenSSL 3 and libsodium.

```sh
git clone https://github.com/ObliviousCompute/Mowsie.git
cd Mowsie
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
./Mowsie.sh
```

On first launch, Mowsie contacts [**`MrScuttleButtons`**](./Invoke), a Scribe who helps you find other peers.

> Select **Relic** and press **Enter** to watch network traffic. **Esc** takes you back.

---

## Android · ARM64 test app

On [Mowsie.com](https://mowsie.com/), tap **CHEESY** to download the test APK.
The [Android Observer](./APK-Observer/) uses the same C++ Relic as Linux.
Opening a profile starts projection to the Shell automatically.

Use test data only. The app has no password. A Quark sends as soon as you
tap the arrow. Sharing a private Worm still asks before granting access.

---

[**`Observer`**](./Observer/) · [**`Relic`**](./Relic/) · [**`Android build instructions`**](./APK-Observer/#build-the-test-app)

[Apache 2.0](./LICENSE) · [Third-party notices](./THIRD_PARTY.md) · [Unicode license](./Observer/Lens/Charms/UNICODE-LICENSE.txt)
