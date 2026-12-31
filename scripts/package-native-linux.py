#!/usr/bin/env python3
"""Package only the native Linux player, its required libraries and notices."""
import argparse
import gzip
import hashlib
import io
import os
from pathlib import Path
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parents[1]
PROGRAM = "estacado"
LIBRARIES = ("libestacado-lzx.so", "librexgpu-xenos.so", "librexruntime.so")
DOCS = {
    "README.md": "docs/NATIVE_LINUX.md",
    "CHANGELOG.md": "CHANGELOG.md",
    "licenses/LICENSE.txt": "LICENSE",
    "licenses/THIRD_PARTY_NOTICES.md": "THIRD_PARTY_NOTICES.md",
}
LICENSES = {
    "Vulkan_Headers.md": "external/ReXGlue/thirdparty/vulkan-headers/LICENSE.md",
    "Vulkan_Headers_Apache-2.0.txt": "external/ReXGlue/thirdparty/vulkan-headers/LICENSES/Apache-2.0.txt",
    "Vulkan_Headers_MIT.txt": "external/ReXGlue/thirdparty/vulkan-headers/LICENSES/MIT.txt",
    "VMA_MIT.txt": "external/ReXGlue/thirdparty/vulkan-memory-allocator/LICENSE.txt",
    "volk_MIT.md": "external/ReXGlue/thirdparty/volk/LICENSE.md",
    "SPIRV_Tools_Apache-2.0.txt": "external/ReXGlue/thirdparty/spirv-tools/LICENSE",
    "SPIRV_Headers.txt": "external/ReXGlue/thirdparty/spirv-headers/LICENSE",
    "glslang.txt": "external/ReXGlue/thirdparty/glslang/LICENSE.txt",
    "aes_128_MIT.txt": "external/ReXGlue/thirdparty/aes_128/LICENSE",
    "tiny_AES_Unlicense.txt": "external/XenonRecomp/thirdparty/tiny-AES-c/unlicense.txt",
    "ReXGlue_and_Xenia_BSD-3-Clause.txt": "external/ReXGlue/LICENSE",
    "XenonRecomp_MIT.txt": "external/XenonRecomp/LICENSE.md",
    "libmspack_LGPL-2.1.txt": "external/ReXGlue/thirdparty/libmspack/libmspack/COPYING.LIB",
    "FFmpeg_LGPL-2.1.txt": "external/ReXGlue/thirdparty/FFmpeg/COPYING.LGPLv2.1",
    "FFmpeg_LICENSE.md": "external/ReXGlue/thirdparty/FFmpeg/LICENSE.md",
    "SDL3_zlib.txt": "external/ReXGlue/thirdparty/sdl3/LICENSE.txt",
    "DearImGui_MIT.txt": "external/ReXGlue/thirdparty/imgui/LICENSE.txt",
    "tomlplusplus_MIT.txt": "external/ReXGlue/thirdparty/tomlplusplus/LICENSE",
    "SIMDe_MIT.txt": "external/ReXGlue/thirdparty/simde/COPYING",
    "fmt_MIT.txt": "external/ReXGlue/thirdparty/fmt/LICENSE",
    "spdlog_MIT.txt": "external/ReXGlue/thirdparty/spdlog/LICENSE",
    "xxHash_BSD-2-Clause.txt": "external/ReXGlue/thirdparty/xxHash/LICENSE",
    "Snappy_BSD-3-Clause.txt": "external/ReXGlue/thirdparty/snappy/COPYING",
    "o1heap_MIT.txt": "external/ReXGlue/thirdparty/o1heap/LICENSE",
    "utfcpp_BSL-1.0.txt": "external/ReXGlue/thirdparty/utfcpp/LICENSE",
    "SMAA_MIT.txt": "external/ReXGlue/src/graphics/shaders/smaa/LICENSE.txt",
}


def check_binary(source, name):
    if source.is_symlink() or not source.is_file():
        raise ValueError(f"Missing regular file {source}")
    data = source.read_bytes()
    if data[:6] != b"\x7fELF\x02\x01" or data[18:20] != b">\0":
        raise ValueError(f"Expected x86-64 ELF in {source}")
    dynamic = subprocess.check_output(["readelf", "--dynamic", source],
                                      env={**os.environ, "LC_ALL": "C"}, text=True)
    if any(token in dynamic.lower() for token in ("openxr", "openvr", "wine", "proton")):
        raise ValueError(f"Unexpected library dependency in {name}")
    for line in dynamic.splitlines():
        if "(RUNPATH)" in line or "(RPATH)" in line:
            paths = line.split("[", 1)[1].split("]", 1)[0].split(":")
            if not set(paths).issubset({"$ORIGIN", "$ORIGIN/lib", "$ORIGIN/../lib"}):
                raise ValueError(f"Nonrelocatable library path in {name}")
    if name == PROGRAM and "[$ORIGIN/lib]" not in dynamic:
        raise ValueError("Missing local library search path")
    if any(flag in data for flag in (b"ESTACADO_TEST_", b"--lift-check", b"--campaign-check",
                                      b"TEST_CAMERA i=", b"LINUX_TEST_", os.fsencode(ROOT.resolve()))):
        raise ValueError(f"Developer content found in {name}")
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("player", type=Path, help="installed player directory")
    parser.add_argument("output", type=Path, help="new .tar.gz file")
    args = parser.parse_args()
    if not args.output.name.endswith(".tar.gz"):
        parser.error("Output must end in .tar.gz")
    stage = args.player.resolve(strict=True)
    if (stage / "lib").is_symlink():
        parser.error("The lib directory must be part of the installation")
    files = {name: ROOT / path for name, path in DOCS.items()}
    files.update({"licenses/" + name: ROOT / path for name, path in LICENSES.items()})
    files[PROGRAM] = stage / PROGRAM
    files.update({"lib/" + name: stage / "lib" / name for name in LIBRARIES})
    expected = {}
    with args.output.open("xb") as raw:
        try:
            with gzip.GzipFile(filename="", fileobj=raw, mode="wb", mtime=0) as gz:
                with tarfile.open(fileobj=gz, mode="w", format=tarfile.USTAR_FORMAT) as archive:
                    for name, source in sorted(files.items()):
                        if name == PROGRAM or name.startswith("lib/"):
                            data = check_binary(source, name)
                        else:
                            data = source.read_bytes()
                        info = tarfile.TarInfo("Estacado-Native/" + name)
                        info.size = len(data)
                        info.mode = 0o755 if name == PROGRAM else 0o644
                        if not data:
                            raise ValueError(f"Empty file {source}")
                        expected[info.name] = (info.mode, hashlib.sha256(data).digest())
                        archive.addfile(info, io.BytesIO(data))
            raw.flush()
            with tarfile.open(args.output, "r:gz") as check:
                for member in check:
                    actual = (member.mode, hashlib.sha256(check.extractfile(member).read()).digest())
                    if not member.isfile() or expected.pop(member.name, None) != actual:
                        raise ValueError(f"Invalid archive member {member.name}")
            if expected:
                raise ValueError("Missing files in archive")
        except BaseException:
            args.output.unlink()
            raise
    print(f"Verified {len(files)} native files in {args.output}")


if __name__ == "__main__":
    main()
