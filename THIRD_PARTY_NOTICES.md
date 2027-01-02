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

### AsyncElegantOTA (`arch/esp32/AsyncElegantOTA`) — MIT licence, with one LGPL file

The directory's `LICENSE` is MIT:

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

**Exception:** `arch/esp32/AsyncElegantOTA/src/Hash.h` is `Copyright (c) 2015 Markus Sattler`
(part of the esp8266 Arduino core) and is licensed under the GNU Lesser General Public License,
version 2.1 or (at your option) any later version (LGPL-2.1-or-later). It is not covered by the
MIT terms above.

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

`lib/nrf52/s140_nrf52_7.3.0_API` and `lib/nrf52/include` are the Nordic SoftDevice S140 API header
sets, redistributed by upstream under Nordic's own licence terms (the pinned upstream tree ships no
separate licence file for them). They are not modified by MeshBlood.

## External build dependencies named by the pinned upstream build files

None of these are vendored in the MeshBlood repository. The pinned `platformio.ini` and variant
`platformio.ini` files name the platforms, frameworks and libraries below; each keeps its own
upstream licence. Where a Blood translation re-implements behaviour that upstream obtains from one
of them, the corresponding licence obligation is recorded here and in `parity-manifest.json` when
the port lands.

### Platforms and frameworks

- `platformio/espressif32@6.11.0`
- pioarduino ESP32 platform (used by some ESP32 variants):
  `https://github.com/pioarduino/platform-espressif32/releases/download/53.03.13-1/platform-espressif32.zip`
- `ststm32@19.7.1`
- `nordicnrf52` (PlatformIO)
- maxgerhardt Raspberry Pi platform (RP2040 variants):
  `https://github.com/maxgerhardt/platform-raspberrypi.git#4e22a0dcdd94eead72fdf56ea59a3d7c8aa2f379`
- `framework-arduinoadafruitnrf52` — MeshCore's fork of Adafruit_nRF52_Arduino:
  `https://github.com/meshcore-dev/Adafruit_nRF52_Arduino#d541301665b40959682252911e57b11df3ee651a`
- `toolchain-gccarmnoneeabi` (PlatformIO ARM toolchain package, via the STM32/nRF52 platforms)
- `platform = native` for the host unit tests

### Libraries (`lib_deps`)

- `adafruit/Adafruit AHTX0 @ ^2.0.5`
- `adafruit/Adafruit BME280 Library @ ^2.3.0`
- `adafruit/Adafruit BME680 Library @ ^2.0.4`
- `adafruit/Adafruit BMP085 Library @ ^1.2.4`
- `adafruit/Adafruit BMP280 Library @ ^2.6.8`
- `adafruit/Adafruit BusIO @ ^1.17.2`
- `adafruit/Adafruit DRV2605 Library @ ^1.2.4`
- `adafruit/Adafruit EPD @ 4.6.1`
- `adafruit/Adafruit GFX Library @ ^1.12.1`
- `adafruit/Adafruit INA219 @ ^1.2.3`
- `adafruit/Adafruit INA260 Library @ ^1.5.3`
- `adafruit/Adafruit INA3221 Library @ ^1.0.1`
- `adafruit/Adafruit LIS3DH @ ^1.2.4`
- `adafruit/Adafruit MLX90614 Library @ ^2.1.5`
- `adafruit/Adafruit NeoPixel @ ^1.10.0` / `@ ^1.12.3`
- `adafruit/Adafruit SH110X @ ^2.1.13` / `@ ~2.1.13` / `@ ^2.1.14`
- `adafruit/Adafruit SHT4x Library @ ^1.0.4`
- `adafruit/Adafruit SHTC3 Library @ ^1.0.1`
- `adafruit/Adafruit SSD1306 @ ^2.5.13`
- `adafruit/Adafruit ST7735 and ST7789 Library @ ^1.11.0`
- `adafruit/Adafruit_VL53L0X @ ^1.2.4`
- `adafruit/RTClib @ ^2.1.3`
- `arduino-libraries/Arduino_LPS22HB @ ^1.0.2`
- `artronshop/ArtronShop_RX8130CE @ 1.0.0`
- `bakercp/CRC32 @ ^2.0.0`
- `bodmer/TFT_eSPI @ ^2.4.31`
- `boschsensortec/BSEC Software Library @ ^1.8.1492`
- `densaugeo/base64 @ ~1.4.0`
- `electroniccats/CayenneLPP @ 1.6.1`
- `end2endzone/NonBlockingRTTTL @ ^1.3.0`
- `ESP32Async/ESPAsyncWebServer @ 3.10.3`
- `finitespace/BME280 @ ^3.0.0`
- `google/googletest @ 1.17.0`
- `jgromes/RadioLib @ 7.8.1`
- `lewisxhe/XPowersLib @ ^0.2.7`
- `lovyan03/LovyanGFX @ ^1.2.7`
- `maxpromer/PCA9557-arduino`
- `melopero/Melopero RV3028 @ ^1.1.0`
- `olikraus/U8g2 @ ^2.35.19`
- `robtillaart/INA226 @ ^0.6.4` / `@ ^0.6.6`
- `rweather/Crypto @ ^0.4.0`
- `sensirion/Sensirion I2C SHT4x @ ^1.1.2`
- `sparkfun/SparkFun u-blox GNSS Arduino Library @ ^2.2.27`
- `stevemarple/MicroNMEA @ ^2.0.6` / `@ ~2.0.6`
- `zinggjm/GxEPD2 @ 1.6.2` / `@ 1.6.9`
- `SPI`, `Wire`, `SubGhz` (platform-provided libraries)
- `file://arch/esp32/AsyncElegantOTA`, `file://arch/stm32/Adafruit_LittleFS_stm32` (in-tree, notices above)
- Git/pinned archives: `adafruit/Adafruit_SPA06_003` 1.0.2,
  `liamcottle/ESP32-CH390#47b401f1de546118b03c18b5689dedec45871f2d`,
  `NMIoT/meshsolar#dfc5330dad443982e6cdd37a61d33fc7252f468b`,
  `oltaco/CustomLFS#0.2.3`,
  `Quency-D/heltec-eink-modules#563dd41fd850a1bc3039b8723da4f3a20fe1c800`,
  `Quency-D/heltec-meshpocket-v2-power` v0.2.0,
  `RAKWireless/RAK13800-W5100S` 1.0.2,
  `SoulOfNoob/GxEPD2`,
  `todd-herbert/heltec-eink-modules#9207eb6ab2b96f66298e0488740218c17b006af7`

## Source-header notices in the pinned upstream tree (audit)

Audited 2027-01-01 by scanning the first 40 lines of every tracked file of the pinned commit for a
copyright line: 92 files matched. The notices remain in the upstream source files; this inventory
records them so translation keeps them. These components are inventory-only at M0 — no MeshBlood
code is derived from them yet.

| Notice (as written in the source) | Files | Where (example) |
| --- | --- | --- |
| `Copyright (c) 2014-2015 Arduino LLC.  All right reserved.` | 19 | `variants/gat562_30s_mesh_kit/variant.cpp` |
| `Copyright (c) 2016 Sandeep Mistry All right reserved.` | 19 | `variants/gat562_30s_mesh_kit/variant.cpp` |
| `Copyright (c) 2018, Adafruit Industries (adafruit.com)` | 19 | `variants/gat562_30s_mesh_kit/variant.cpp` |
| `Copyright (C) 2023 Seeed K.K.` | 18 | `variants/heltec_mesh_solar/variant.h` |
| `Copyright (c) Nordic Semiconductor ASA` (2011–2018 variants) | 36 | `lib/nrf52/include/ble.h` |
| `Copyright (c) 2017, Arm Limited. All rights reserved.` | 5 | `arch/stm32/Adafruit_LittleFS_stm32/src/littlefs/LICENSE.md` |
| `Copyright (c) 2019 Ha Thach for Adafruit Industries` | 4 | `arch/stm32/Adafruit_LittleFS_stm32/src/Adafruit_LittleFS.cpp` |
| `Copyright (c) 2018 by ThingPulse, Daniel Eichhorn` | 3 | `src/helpers/ui/OLEDDisplay.cpp` |
| `Copyright (c) 2018 by Fabrice Weinberg` | 3 | `src/helpers/ui/OLEDDisplay.cpp` |
| `Copyright (c) 2019 hathach for Adafruit Industries` | 2 | `src/helpers/stm32/InternalFileSystem.cpp` |
| `Copyright (c) 2019 by Helmut Tschemernjak - www.radioshuttle.de` | 2 | `src/helpers/ui/OLEDDisplay.cpp` |
| `Copyright (c) 2019 Ayush Sharma` | 1 | `arch/esp32/AsyncElegantOTA/LICENSE` |
| `Copyright (c) 2015 Markus Sattler. All rights reserved.` | 1 | `arch/esp32/AsyncElegantOTA/src/Hash.h` |
| `Copyright (c) 2015 Orson Peters <orsonpeters@gmail.com>` | 1 | `lib/ed25519/license.txt` |
| `Copyright (c) 2025 Scott Powell / rippleradios.com` | 1 | `license.txt` |
| `Copyright (c) 2024 by Heltec AutoMation` | 1 | `src/helpers/ui/ST7789Spi.h` |
| `@copyright Copyright (c) 2021` (author Bernd Giesecke, RAKwireless) | 1 | `src/helpers/sensors/RAK12035_SoilMoisture.h` |

Licence classification of the headers (from the licence text in the files themselves):

- **LGPL-2.1-or-later — 20 files.** `arch/esp32/AsyncElegantOTA/src/Hash.h` (Markus Sattler) and
  19 variant files — the `variant.cpp` / `variant.h` pairs of `gat562_30s_mesh_kit`,
  `gat562_mesh_evb_pro`, `gat562_mesh_tracker_pro`, `gat562_mesh_watch13`,
  `lilygo_t_impulse_plus`, `muziworks_r1_neo`, `nano_g2_ultra`, `rak3401`, `rak4631`, plus
  `variants/meshtiny/variant.cpp` (its `variants/meshtiny/variant.h` exists but does not carry the
  LGPL paragraph). These carry the GNU Lesser General Public
  License v2.1-or-later text with the Arduino LLC / Sandeep Mistry / Adafruit copyright notices.
  They are the LGPL exception to the MIT classification of the AsyncElegantOTA directory.
- **MIT (stated in the file).** 18 variant files carry `Copyright (C) 2023 Seeed K.K.` with MIT
  terms; the ThingPulse/Heltec `OLEDDisplay.*` and `ST7789Spi.h` headers and the Adafruit
  `Adafruit_LittleFS.cpp` / `InternalFileSystem.cpp` headers carry the MIT permission notice in full.
- **Nordic Semiconductor ASA 5-clause licence.** `lib/nrf52` headers (see `lib/nrf52/include/ble.h`).
- The remaining 60 of the 97 variant `variant.cpp` / `variant.h` files carry no copyright notice.
  Of the 37 that do, 19 are the LGPL files above and 18 are the Seeed MIT files.

Obligation note for translation: LGPL-2.1-or-later source is not relicensed by MeshBlood's MIT
licence. If a Blood translation is derived from any of these 20 LGPL files, the derived work must
keep the LGPL notice and terms and remain distributable under LGPL-2.1-or-later; nothing in this
repository has been derived from them yet.

## Adafruit GFX Library — classic 5x7 font (BSD licence)

`src/platform/ssd1306.blood` embeds the classic 5x7 font table (`glcdfont.c`) from the
Adafruit GFX Library, which upstream MeshCore pulls in through the Adafruit SSD1306 display
library. The glyph data is copied verbatim (1280 bytes, 256 glyphs x 5 columns); the drawing
functions around it are a Blood translation of the Adafruit_GFX / Adafruit_SSD1306 behaviour,
not a copy of their source.

```
Software License Agreement (BSD License)

Copyright (c) 2012 Adafruit Industries.  All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

- Redistributions of source code must retain the above copyright notice,
  this list of conditions and the following disclaimer.
- Redistributions in binary form must reproduce the above copyright notice,
  this list of conditions and the following disclaimer in the documentation
  and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
POSSIBILITY OF SUCH DAMAGE.
```

## Build-time libraries referenced by the MeshBlood firmware translations

The ESP-IDF firmware shims link ESP-IDF v6.1.1 (Apache-2.0) and the Blood runtime; the
SSD1306 I2C transport uses the `esp_driver_i2c` component. These are build dependencies of
the firmware projects in `firmware/`, not code copied into this repository.

## Blood

Blood compiler and standard library: <https://github.com/anomalyco/blood> — MIT License,
Copyright (c) 2026 Anomaly. The ESP32 target work lives in
[hermes-gadget/Blood-ESP32](https://github.com/hermes-gadget/Blood-ESP32); its notices page links the
Espressif LLVM/Clang and ESP-IDF licence texts rather than reproducing them.
