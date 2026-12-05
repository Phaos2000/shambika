#!/usr/bin/env bash
set -euo pipefail
target="$1"
common=(-S plugin -B build -DBUILD_TESTING=ON -DAMBIKA_TEST_EXTERNAL_PACKAGE=ON)
host=build/ambika_plugin_host_test_artefacts/Release/ambika_plugin_host_test
runner=()
case "$target" in
  windows-x64) cmake "${common[@]}" -G "Visual Studio 17 2022" -A x64; host="$host.exe" ;;
  windows-x86) cmake "${common[@]}" -G "Visual Studio 17 2022" -A Win32; host="$host.exe" ;;
  linux-i386)
    cmake "${common[@]}" -G Ninja -DCMAKE_BUILD_TYPE=Release '-DCMAKE_C_FLAGS=-msse2 -mfpmath=sse' '-DCMAKE_CXX_FLAGS=-msse2 -mfpmath=sse'
    runner=(xvfb-run -a) ;;
  linux-x64)
    cmake "${common[@]}" -G Ninja -DCMAKE_BUILD_TYPE=Release
    runner=(xvfb-run -a) ;;
  mac-arm64|mac-intel)
    cmake "${common[@]}" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="$(uname -m)" ;;
  *) exit 2 ;;
esac
cmake --build build --config Release --parallel 2 --target ambika_plugin_host_test
test -f "$host"
bundle="$(pwd)/extracted/Shambika.vst3"
case "$target" in
  linux-i386)
    readelf -h "$host" | grep ELF32
    readelf -h "$bundle/Contents/i386-linux/Shambika.so" | grep ELF32
    ;;
  linux-x64)
    readelf -h "$host" | grep ELF64
    readelf -h "$bundle/Contents/x86_64-linux/Shambika.so" | grep ELF64
    ;;
  mac-*)
    lipo "$host" -verify_arch "$(uname -m)"
    lipo "$bundle/Contents/MacOS/Shambika" -verify_arch "$(uname -m)"
    ;;
  windows-*) file "$host" "$bundle"/Contents/*-win/*.vst3 ;;
esac
status=0
"${runner[@]}" "$host" "$bundle" 2>&1 | tee standard.log || status=1
"${runner[@]}" "$host" "$bundle" --matrix 12 2>&1 | tee lifecycle-matrix.log || status=1
# Thirty minutes of concurrent audio/GUI operation at three sample rates.
for profile in "48000 128" "96000 256" "192000 512"; do
  read -r rate block <<< "$profile"
  "${runner[@]}" "$host" "$bundle" --concurrent-soak 600 "$rate" "$block" 2>&1 | tee "concurrent-${rate}-${block}.log" || status=1
done
exit "$status"
