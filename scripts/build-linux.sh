#!/usr/bin/env bash
# Build the native player and run the host tests. Generate the guest locally first.
set -euo pipefail
root="$(cd -- "$(dirname -- "$0")/.." && pwd)"
out="${ESTACADO_LINUX_BUILD:-$root/build/native-linux}"
glue="${REX_DIR:-$root/external/ReXGlue}"
export CC="${CC:-clang}" CXX="${CXX:-clang++}"
jobs="${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
if [[ $(uname -sm) != 'Linux x86_64' ]]; then
    echo 'Use an x86-64 Linux host' >&2
    exit 1
fi
mkdir -p "$out"
out="$(cd "$out" && pwd)"
cmake -G Ninja -S "$glue" -B "$out/build" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=23 \
    -DREXGLUE_OUTPUT_DIR="$out/bin" -DREXGLUE_USE_D3D12=OFF \
    -DREXGLUE_USE_VULKAN=ON -DREXGLUE_ENABLE_OPENXR=OFF \
    -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON -DCMAKE_INSTALL_RPATH_USE_LINK_PATH=OFF -DREXGLUE_ENABLE_TRACY=OFF \
    -DSDL_WAYLAND=OFF -DSDL_X11=ON \
    -DREXGLUE_BUILD_TESTS=OFF -DREXGLUE_ENABLE_SANITIZERS=OFF \
    -DREXGLUE_GPU_THINLTO=OFF -DREXGLUE_ENABLE_FIDELITYFX=OFF \
    -DREXGLUE_GPU_DIAGNOSTICS=OFF "$@"
cmake --build "$out/build" --target rexgpu-xenos -j "$jobs"
cmake -G Ninja -S "$root/runtime/linux" -B "$out/guest" \
    -DCMAKE_BUILD_TYPE=Release -DREX_DIR="$glue" -DREX_BIN="$out/bin" \
    -DBUILD_GUEST="${BUILD_GUEST:-ON}" -DTEST_PRESENTATION="${TEST_PRESENTATION:-OFF}" \
    -DTEST_X11_PIXELS="${TEST_X11_PIXELS:-OFF}" \
    -DXENON_DIR="${XENON_DIR:-$root/external/XenonRecomp}" \
    -DPPC_DIR="${PPC_DIR:-$root/generated/ppc}" \
    -DSIMDE_DIR="${SIMDE_DIR:-$root/external/XenonRecomp/thirdparty/simde}"
cmake --build "$out/guest" -j "$jobs"
ctest --test-dir "$out/guest" --output-on-failure
if [[ -x "$out/guest/estacado" ]] && grep -qx 'BUILD_GUEST:BOOL=ON' "$out/guest/CMakeCache.txt"; then
    cmake --install "$out/guest" --prefix "$out/player" --strip
    "$out/player/estacado" --version
    printf 'Launch the native player with %q\n' "$out/player/estacado"
fi
