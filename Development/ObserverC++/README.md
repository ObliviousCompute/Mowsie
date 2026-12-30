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

Download the [ARM64 AppImage](https://mowsie.com/downloads/Mowsie-arm64.AppImage) for a 64-bit Raspberry Pi or the [x86-64 AppImage](https://mowsie.com/downloads/Mowsie-x86_64.AppImage) for an Intel or AMD PC. Both require glibc 2.38 or newer, run in a terminal and keep a separate profile from the native build. The ARM64 image was tested on a Raspberry Pi 4 running Debian 13 and omits the optional GTK 4 clipboard helper.

From the download folder on Linux:

```sh
image=
case "$(uname -m)" in
  aarch64|arm64) image=Mowsie-arm64.AppImage ;;
  x86_64)        image=Mowsie-x86_64.AppImage ;;
  *)             echo "No AppImage for this architecture" ;;
esac
[ -n "${image:-}" ] && chmod +x "$image" && "./$image"
```

If FUSE is unavailable, run `"./$image" --appimage-extract-and-run` instead.

</details>

---

[**`Apache 2.0`**](../../LICENSE)`∙`[**`Notice`**](../../NOTICE.md)
