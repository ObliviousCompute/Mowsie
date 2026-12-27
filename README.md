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

On [Mowsie.com](https://mowsie.com/), tap **CHEESY** for the **ARM64 test APK**
(build 8, 3.91 MiB). The [Android Observer](./APK-Observer/) uses the same
C++ Relic as Linux. Opening a profile starts projection automatically.

A **Facet** shares a public Mowsie, Field or Worm reference. Paste one into
a Quark or a Worm, check the card, then tap the arrow. **Etch into Prism**
requests the reference. Only a **Scale** grants access to a private Worm.

**Use test data only.** This test app has no app password. Sending a
Quark or choosing a Scale recipient takes effect without a second
confirmation. Update the Scribes and both clients before sharing a Worm
Facet in a Quark: older Relics reject the new attachment type.

---

[**`Observer`**](./Observer/) · [**`Relic`**](./Relic/) · [**`Android build instructions`**](./APK-Observer/#build-the-test-app)

[Apache 2.0](./LICENSE) · [Third-party notices](./THIRD_PARTY.md) · [Unicode license](./Observer/Lens/Charms/UNICODE-LICENSE.txt)
