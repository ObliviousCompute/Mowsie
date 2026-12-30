# C++ Observer

[Conjurers](../README.md) · [Relic](../Relic/)

## Build and run on Linux

For a desktop or a 64-bit Raspberry Pi, install Git, a C++20 compiler, CMake 3.20 or newer, and the development files for OpenSSL 3 or newer and libsodium. GTK 4 is optional for the clipboard helper.

```sh
git clone https://github.com/ObliviousCompute/Mowsie.git
cd Mowsie/Development
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
./Mowsie.sh
```

New profiles start with **MrScuttleButtons** as a Scribe from the [public Invoke](../Relic/Invoke). Select **Relic** and press **Enter** to watch traffic. Press **Esc** to return.

<details>
<summary>Linux AppImage and profiles</summary>

The [AppImage](https://obliviouscompute.com/Artifacts/Mowsie/Mowsie.AppImage) runs in a terminal on x86-64 Linux with glibc 2.38 or newer. It keeps a separate profile from the native build.

From the download folder:

```sh
chmod +x Mowsie.AppImage
./Mowsie.AppImage
```

If FUSE is unavailable, run `./Mowsie.AppImage --appimage-extract-and-run`.

</details>

---

[**`Apache 2.0`**](../../LICENSE)`∙`[**`Notice`**](../../NOTICE.md)
