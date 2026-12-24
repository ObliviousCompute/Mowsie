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

[**`Observer`**](./Observer/) · [**`Relic`**](./Relic/) · [**`Android demo`**](./APK-Observer/) *(simulation only)*

[Apache 2.0](./LICENSE) · [Third-party notices](./THIRD_PARTY.md) · [Unicode license](./Observer/Lens/Charms/UNICODE-LICENSE.txt)
