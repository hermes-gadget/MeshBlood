# Third-party notices

MeshBlood is an independent translation of MeshCore. The notices below cover the upstream work
MeshBlood is derived from and the other third-party components present in the pinned upstream
tree (`0ec908371c9e3e6c9244edff323990cfcf794a88`).

## MeshCore

Source: <https://github.com/meshcore-dev/MeshCore> · commit `0ec908371c9e3e6c9244edff323990cfcf794a88`

```
MIT License

Copyright (c) 2025 Scott Powell / rippleradios.com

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
```

Translated MeshBlood sources retain this notice at file level or through the source map recorded in
`parity-manifest.json`.

## Components bundled in the upstream tree

### ed25519 (`lib/ed25519`) — zlib licence

Copyright (c) 2015 Orson Peters <orsonpeters@gmail.com>

```
This software is provided 'as-is', without any express or implied warranty. In no event will the
authors be held liable for any damages arising from the use of this software.

Permission is granted to anyone to use this software for any purpose, including commercial
applications, and to alter it and redistribute it freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not claim that you wrote the
   original software. If you use this software in a product, an acknowledgment in the product
   documentation would be appreciated but is not required.

2. Altered source versions must be plainly marked as such, and must not be misrepresented as
   being the original software.

3. This notice may not be removed or altered from any source distribution.
```

### AsyncElegantOTA (`arch/esp32/AsyncElegantOTA`) — MIT licence

Copyright (c) 2019 Ayush Sharma

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and
associated documentation files (the "Software"), to deal in the Software without restriction,
including without limitation the rights to use, copy, modify, merge, publish, distribute,
sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or
substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT
NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

### littlefs (`arch/stm32/Adafruit_LittleFS_stm32/src/littlefs`) — BSD-3-Clause

Copyright (c) 2017, Arm Limited. All rights reserved.

Redistribution and use in source and binary forms, with or without modification, are permitted
provided that the following conditions are met:

- Redistributions of source code must retain the above copyright notice, this list of conditions
  and the following disclaimer.
- Redistributions in binary form must reproduce the above copyright notice, this list of
  conditions and the following disclaimer in the documentation and/or other materials provided with
  the distribution.
- Neither the name of ARM nor the names of its contributors may be used to endorse or promote
  products derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR
IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER
IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT
OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

### Nordic nRF5 SDK (`lib/nrf52`) — vendor SDK

`lib/nrf52/s140_nrf52_7.3.0_API` is the Nordic SoftDevice S140 API header set, redistributed by
upstream under Nordic's own licence terms. It is not modified by MeshBlood.

## External build dependencies named by upstream `platformio.ini`

These libraries are not vendored in the MeshBlood repository; where a Blood translation
re-implements behaviour that upstream obtains from them, the corresponding licence obligation is
recorded here and in `parity-manifest.json` when the port lands.

- `jgromes/RadioLib @ 7.8.1`
- `rweather/Crypto @ ^0.4.0`
- `adafruit/RTClib @ ^2.1.3`
- `melopero/Melopero RV3028 @ ^1.1.0`
- `electroniccats/CayenneLPP @ 1.6.1`
- platformio/espressif32 @ 6.11.0 toolchain and framework packages

## Blood

Blood compiler and standard library: <https://github.com/anomalyco/blood> — MIT License,
Copyright (c) 2026 Anomaly. The ESP32 target work lives in
[hermes-gadget/Blood-ESP32](https://github.com/hermes-gadget/Blood-ESP32); Espressif LLVM/Clang and
ESP-IDF components carry their own upstream notices, reproduced there.
