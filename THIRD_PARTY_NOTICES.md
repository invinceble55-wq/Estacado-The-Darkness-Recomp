# Third-party notices

Estacado's own source code is under the MIT licence (LICENSE). It builds on
and ships with the components below, each under its own licence. The full
licence texts are in the `licenses` folder of a release package and in each
component's source.

## Source components (built from source)

| Component | Licence | Where | In the release binaries |
|---|---|---|---|
| ReXGlue SDK (Tom Clay), with code derived from Xenia (Ben Vanik and the Xenia project contributors), plus this project's changes | BSD-3-Clause | `external/ReXGlue` (fork) | `rexruntime.dll`, `rexgpu-xenos.dll`; the settings panel in `TheDarkness.exe` and `TheDarknessSettings.exe` |
| Parts of this project's runtime (kernel and file-system contracts) modelled on Xenia | BSD-3-Clause (Xenia notice kept) | `runtime/` | `TheDarkness.exe` |
| XenonRecomp / XenonUtils (hedge-dev and contributors) | MIT | `external/XenonRecomp` (fork) | `TheDarkness.exe` (XEX loader); the recompiler at build time |
| libmspack (Stuart Caie) - LZX decoder | LGPL-2.1 | ReXGlue and XenonRecomp `thirdparty/libmspack` | `rexruntime.dll`; `mspack_lzx.dll` (a separate library the game executable loads, replaceable with your own build) |
| FFmpeg (libavcodec, libavutil subset) | LGPL-2.1-or-later | ReXGlue `thirdparty/FFmpeg` | `rexruntime.dll`, `TheDarknessSettings.exe` |
| SDL 3 | zlib | ReXGlue `thirdparty/sdl3` | `rexruntime.dll`, `TheDarknessSettings.exe` |
| Dear ImGui (including the ProggyClean/ProggyTiny font data) | MIT | ReXGlue `thirdparty/imgui` | `rexruntime.dll`, `TheDarknessSettings.exe` |
| toml++ | MIT | `thirdparty/tomlplusplus` | all executables |
| SIMDe | MIT | `thirdparty/simde` | all executables |
| fmt | MIT | ReXGlue `thirdparty/fmt` | `rexruntime.dll` |
| spdlog | MIT | ReXGlue `thirdparty/spdlog` | `rexruntime.dll` |
| xxHash | BSD-2-Clause | `thirdparty/xxhash` | `rexruntime.dll`, `rexgpu-xenos.dll` |
| Snappy (Google) | BSD-3-Clause | ReXGlue `thirdparty/snappy` | `rexgpu-xenos.dll` |
| o1heap | MIT | ReXGlue `thirdparty/o1heap` | `rexruntime.dll` |
| disruptorplus | MIT | ReXGlue `thirdparty/disruptorplus` | `rexruntime.dll` |
| aes_128 (LuoPeng), DES (F. Fallahi), picosha2 (okdshin) | MIT | ReXGlue `thirdparty` | `rexruntime.dll` |
| tiny-AES-c | Unlicense | XenonRecomp `thirdparty/tiny-AES-c` | `TheDarkness.exe` |
| TinySHA1 (S. Mohapatra) | ISC-style | XenonRecomp `thirdparty/TinySHA1` | build only |
| utfcpp | BSL-1.0 | ReXGlue `thirdparty/utfcpp` | `rexruntime.dll` |
| stb_image | MIT / public domain | ReXGlue `thirdparty/stb` | `rexruntime.dll`, `rexgpu-xenos.dll` |
| SMAA (Jorge Jimenez, Jose I. Echevarria, Belen Masia, Fernando Navarro, Diego Gutierrez) | MIT | ReXGlue `src/graphics/shaders/smaa` | `rexgpu-xenos.dll` |
| AMD FidelityFX CAS and FSR 1 shaders (in Xenia's presenter) | MIT | ReXGlue `src/ui/shaders` | `rexruntime.dll` |
| DXBC checksum (AMD; inherited from Xenia, no licence text upstream) | see source | ReXGlue `thirdparty/dxbc` | `rexgpu-xenos.dll` |
| AMD FidelityFX SDK (FSR 3.1 upscaler runtime, signed prebuilt) | MIT | `licenses/AMD_FidelityFX_SDK_LICENSE.txt` | `amd_fidelityfx_dx12.dll` (unmodified) |
| Intel XeSS SDK (upscaler runtime) | Intel Simplified Software License | `licenses/Intel_XeSS_SDK_LICENSE.txt` | `libxess.dll` (unmodified) |
| NVIDIA DLSS SDK (DLSS Super Resolution runtime and the NVIDIA NGX code it is loaded through) | NVIDIA RTX SDKs License (proprietary; NOT covered by this project's MIT licence) | `licenses/NVIDIA_DLSS_SDK_LICENSE.txt`, `licenses/NVIDIA_DLSS_END_USER_TERMS.txt` | `nvngx_dlss.dll` (unmodified) and the NGX code linked into `rexgpu-xenos.dll` |

The LGPL components are used unmodified. Their complete source is available
at the locations above (and from their upstream projects); the release
package points to the exact revisions.

## Vulkan and native Linux

Vulkan builds use the ReXGlue Vulkan backend and the components below.
See the package's licence texts and the corresponding submodules under
`external/ReXGlue/thirdparty` for authors and copyright notices.

| Component | Source directory | Licence |
| --- | --- | --- |
| Vulkan Headers | `vulkan-headers` | Apache-2.0 or MIT as indicated upstream |
| Vulkan Memory Allocator | `vulkan-memory-allocator` | MIT |
| volk | `volk` | MIT |
| SPIRV-Tools | `spirv-tools` | Apache-2.0 |
| SPIRV-Headers | `spirv-headers` | MIT, with exceptions listed in the upstream LICENSE |
| glslang | `glslang` | See the upstream LICENSE.txt for the individual components |

The native Linux equivalents of `TheDarkness.exe`, `rexruntime.dll`
and `rexgpu-xenos.dll` are `estacado`, `librexruntime.so` and
`librexgpu-xenos.so`. The Linux player also uses `libestacado-lzx.so`
for the libmspack LZX decoder. The native archive has no Windows settings
launcher, Streamline or vendor upscaling libraries.

Build tools include the binutils PowerPC disassembler (GPL-2.0-or-later,
in XenonRecomp and ReXGlue `thirdparty/disasm`), CLI11, inja and Catch2.

## Windows graphics components

AMD, FidelityFX and FSR are trademarks of Advanced Micro Devices, Inc. Intel and XeSS are trademarks of Intel Corporation.
Packages with Frame Generation also ship the unmodified NVIDIA Streamline
interposer, common, PCL, Reflex and DLSS-G plugins and the NVIDIA DLSS-G
runtime (nvngx_dlssg.dll). See licenses/Streamline_MIT.txt,
licenses/Streamline_third_party.md, licenses/NVIDIA_DLSSG_LICENSE.txt,
licenses/NVIDIA_REFLEX_LICENSE.txt and licenses/NVIDIA_DLSS_END_USER_TERMS.txt.
The proprietary NVIDIA binaries are excluded from this project's MIT license.

This product uses NVIDIA DLSS. NVIDIA, the NVIDIA logo, GeForce, GeForce RTX, RTX and DLSS are
trademarks and/or registered trademarks of NVIDIA Corporation in the U.S. and other countries.
The NVIDIA components are licensed by NVIDIA under its own terms; this project's open-source
licence does not apply to them, and they may only be used as part of this application.

## Launcher updater

The launcher uses stb_image (public domain option) and nlohmann/json.

Licensed under the MIT License <http://opensource.org/licenses/MIT>.
SPDX-License-Identifier: MIT
Copyright (c) 2013-2022 Niels Lohmann <http://nlohmann.me>.

Permission is hereby  granted, free of charge, to any  person obtaining a copy
of this software and associated  documentation files (the "Software"), to deal
in the Software  without restriction, including without  limitation the rights
to  use, copy,  modify, merge,  publish, distribute,  sublicense, and/or  sell
copies  of  the Software,  and  to  permit persons  to  whom  the Software  is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE  IS PROVIDED "AS  IS", WITHOUT WARRANTY  OF ANY KIND,  EXPRESS OR
IMPLIED,  INCLUDING BUT  NOT  LIMITED TO  THE  WARRANTIES OF  MERCHANTABILITY,
FITNESS FOR  A PARTICULAR PURPOSE AND  NONINFRINGEMENT. IN NO EVENT  SHALL THE
AUTHORS  OR COPYRIGHT  HOLDERS  BE  LIABLE FOR  ANY  CLAIM,  DAMAGES OR  OTHER
LIABILITY, WHETHER IN AN ACTION OF  CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE  OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## TinySHA1

Copyright (c) 2012-22 SAURAV MOHAPATRA <mohaps@gmail.com>

Permission to use, copy, modify, and distribute this software for any
purpose with or without fee is hereby granted, provided that the above
copyright notice and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
