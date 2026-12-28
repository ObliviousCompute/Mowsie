# NOTICE

## Mowsie

Copyright © 2026 ObliviousCompute

Mowsie is a working implementation of [Oblivious Compute](https://github.com/ObliviousCompute/ObliviousCompute).
Except where otherwise noted, Mowsie is licensed under the [Apache License, Version 2.0](./LICENSE).

Third-party materials retain their own copyrights and license terms. These notices
are informational and do not modify the Apache License.

## Software and build tools

- **Android.** The [Android app](./Development/ObserverAPK/app/build.gradle.kts) uses AndroidX, Material Components for Android, Kotlin, Kotlin coroutines and ZXing Core under the [Apache License, Version 2.0](./LICENSE). The [Gradle Wrapper](./Development/ObserverAPK/gradle/wrapper/) is distributed under the same license.
- **OpenSSL.** Mowsie uses libcrypto from the [OpenSSL Project](https://www.openssl.org/), licensed under the [Apache License, Version 2.0](./LICENSE). See the [OpenSSL authors](https://github.com/openssl/openssl/blob/openssl-3.5.10/AUTHORS.md).
- **Linux.** The Flatpak uses GNU libstdc++ under the [GNU General Public License, version 3](https://www.gnu.org/licenses/gpl-3.0.html) with the [GCC Runtime Library Exception, version 3.1](https://www.gnu.org/licenses/gcc-exception-3.1.html). The package includes the license and exception texts in `/app/share/licenses/com.mowsie.Mowsie/`.
- **AppImage.** The Linux AppImage uses [uruntime 0.8.5](https://github.com/VHSgunzo/uruntime/tree/v0.8.5) (MIT), zlib, Brotli and Zstandard. It also uses GNU libstdc++ under the GCC Runtime Library Exception described above. The license texts are included in `usr/share/licenses/com.mowsie.Mowsie/` inside the image.

## libsodium

The Android and Linux builds use [libsodium](https://libsodium.org/).

```text
/*
 * ISC License
 *
 * Copyright (c) 2013-2026
 * Frank Denis <j at pureftpd dot org>
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */
```

## BIP-39 English word list

[Crumbs.inc](./Development/Relic/Inlay/Hex/Crumbs.inc) contains the 2,048 words from the
[BIP-39 English word list](https://github.com/bitcoin/bips/blob/master/bip-0039/english.txt).
[BIP-39](https://github.com/bitcoin/bips/blob/master/bip-0039.mediawiki) credits
Marek Palatinus, Pavol Rusnak, Aaron Voisine and Sean Bowe and specifies the MIT License.
The [original notice](./Development/Relic/Inlay/Hex/THIRD_PARTY.md) is also kept with the word list.

### MIT License

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## Unicode emoji data

[Emoji.inc](./Development/ObserverC++/Lens/Charms/Emoji.inc) is derived from the fully qualified entries in
[Unicode Emoji 18.0](https://www.unicode.org/Public/18.0.0/emoji/emoji-test.txt).
The [Unicode license](./Development/ObserverC++/Lens/Charms/UNICODE-LICENSE.txt) is also kept with the data.

```text
UNICODE LICENSE V3

COPYRIGHT AND PERMISSION NOTICE

Copyright © 1991-2026 Unicode, Inc.

NOTICE TO USER: Carefully read the following legal agreement. BY
DOWNLOADING, INSTALLING, COPYING OR OTHERWISE USING DATA FILES, AND/OR
SOFTWARE, YOU UNEQUIVOCALLY ACCEPT, AND AGREE TO BE BOUND BY, ALL OF THE
TERMS AND CONDITIONS OF THIS AGREEMENT. IF YOU DO NOT AGREE, DO NOT
DOWNLOAD, INSTALL, COPY, DISTRIBUTE OR USE THE DATA FILES OR SOFTWARE.

Permission is hereby granted, free of charge, to any person obtaining a
copy of data files and any associated documentation (the "Data Files") or
software and any associated documentation (the "Software") to deal in the
Data Files or Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, and/or sell
copies of the Data Files or Software, and to permit persons to whom the
Data Files or Software are furnished to do so, provided that either (a)
this copyright and permission notice appear with all copies of the Data
Files or Software, or (b) this copyright and permission notice appear in
associated Documentation.

THE DATA FILES AND SOFTWARE ARE PROVIDED "AS IS", WITHOUT WARRANTY OF ANY
KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF
THIRD PARTY RIGHTS.

IN NO EVENT SHALL THE COPYRIGHT HOLDER OR HOLDERS INCLUDED IN THIS NOTICE
BE LIABLE FOR ANY CLAIM, OR ANY SPECIAL INDIRECT OR CONSEQUENTIAL DAMAGES,
OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THE DATA
FILES OR SOFTWARE.

Except as contained in this notice, the name of a copyright holder shall
not be used in advertising or otherwise to promote the sale, use or other
dealings in these Data Files or Software without prior written
authorization of the copyright holder.
```
