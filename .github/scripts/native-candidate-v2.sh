#!/usr/bin/env bash
set -euo pipefail
target="$1"
phase="$2"
common=(-S plugin -B build -DBUILD_TESTING=ON)
targets=(AmbikaPlugin_VST3 AmbikaPlugin_Standalone ambika_engine_test ambika_filter_bench ambika_note_level_test ambika_preset_test ambika_knob_feel_test ambika_ui_test)
host=build/ambika_plugin_host_test_artefacts/Release/ambika_plugin_host_test
ui=build/ambika_ui_test_artefacts/Release/ambika_ui_test
runner=()
suffix=zip
case "$target" in
  windows-x64) generator=(-G "Visual Studio 17 2022" -A x64); host="$host.exe"; ui="$ui.exe" ;;
  windows-x86) generator=(-G "Visual Studio 17 2022" -A Win32); host="$host.exe"; ui="$ui.exe" ;;
  linux-i386)
    generator=(-G Ninja -DCMAKE_BUILD_TYPE=Release '-DCMAKE_C_FLAGS=-msse2 -mfpmath=sse' '-DCMAKE_CXX_FLAGS=-msse2 -mfpmath=sse')
    runner=(xvfb-run -a); suffix=tar.gz ;;
  linux-x64)
    generator=(-G Ninja -DCMAKE_BUILD_TYPE=Release)
    runner=(xvfb-run -a); suffix=tar.gz ;;
  mac-arm64|mac-intel)
    generator=(-G Ninja -DCMAKE_BUILD_TYPE=Release '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=10.13)
    targets+=(AmbikaPlugin_AU) ;;
  *) exit 2 ;;
esac
archive="Shambika-candidate2-$target.$suffix"
if [ "$phase" = build ]; then
  cmake "${common[@]}" "${generator[@]}"
  cmake --build build --config Release --parallel 2 --target "${targets[@]}"
  root=build/AmbikaPlugin_artefacts/Release
  mkdir -p dist
  cp LICENSE dist/
  case "$target" in
    linux-*)
      cp -a "$root/VST3/Shambika.vst3" "$root/Standalone/Shambika" dist/
      if [ "$target" = linux-i386 ]; then arch=i386; cls=ELF32; else arch=x86_64; cls=ELF64; fi
      readelf -h "dist/Shambika.vst3/Contents/$arch-linux/Shambika.so" | grep "$cls"
      readelf -h dist/Shambika | grep "$cls"
      tar -C dist -czf "$archive" .
      ;;
    windows-*)
      cp -r "$root/VST3/Shambika.vst3" dist/
      cp "$root/Standalone/Shambika.exe" dist/
      if [ "$target" = windows-x86 ]; then arch=x86; cls='PE32 executable'; else arch=x86_64; cls='PE32+ executable'; fi
      file "dist/Shambika.vst3/Contents/$arch-win/Shambika.vst3" | grep -F "$cls"
      file dist/Shambika.exe | grep -F "$cls"
      python -c "import shutil; shutil.make_archive('$archive'[:-4], 'zip', 'dist')"
      ;;
    mac-*)
      ditto "$root/VST3/Shambika.vst3" dist/Shambika.vst3
      ditto "$root/AU/Shambika.component" dist/Shambika.component
      ditto "$root/Standalone/Shambika.app" dist/Shambika.app
      for bundle in dist/Shambika.vst3 dist/Shambika.component dist/Shambika.app; do
        executable=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$bundle/Contents/Info.plist")
        lipo "$bundle/Contents/MacOS/$executable" -verify_arch arm64 x86_64
        codesign --verify --deep --strict "$bundle"
      done
      ditto -c -k --sequesterRsrc dist "$archive"
      ;;
  esac
  if command -v sha256sum >/dev/null; then sha256sum "$archive" | tee package-sha256.log; else shasum -a 256 "$archive" | tee package-sha256.log; fi
  # Only the native i386 testing host needs this architecture lookup fix.
  # Apply after the actual candidate has already been archived.
  if [ "$target" = linux-i386 ]; then
    source=plugin/third_party/JUCE/modules/juce_audio_processors_headless/format_types/juce_VST3PluginFormatImpl.h
    test "$(grep -c 'return unameData.machine;' "$source")" -eq 1
    sed -i 's/return unameData.machine;/return "i386"; \/\/ i386 host process architecture/' "$source"
  fi
  cmake --build build --config Release --parallel 2 --target ambika_plugin_host_test
  exit 0
fi
test "$phase" = test
mkdir -p extracted
case "$target" in
  linux-*) tar -xzf "$archive" -C extracted ;;
  windows-*) unzip -q "$archive" -d extracted ;;
  mac-*) ditto -x -k "$archive" extracted ;;
esac
bundle="$(pwd)/extracted/Shambika.vst3"
status=0
"${runner[@]}" ctest --test-dir build -C Release --output-on-failure 2>&1 | tee ctest.log || status=1
"${runner[@]}" "$host" "$bundle" 2>&1 | tee packaged-host.log || status=1
"${runner[@]}" "$host" "$bundle" --matrix 2>&1 | tee vst3-matrix.log || status=1
"${runner[@]}" "$host" "$bundle" --soak 180 2>&1 | tee soak.log || status=1
for mode in panel-backdrop one-shot external-actions popup-entry pixel-one-shot; do
  "${runner[@]}" "$ui" "--$mode-only" 2>&1 | tee "ui-$mode.log" || status=1
done
case "$target" in
  linux-*)
    result=0
    timeout 20s xvfb-run -a extracted/Shambika > standalone.log 2>&1 || result=$?
    if [ "$result" != 124 ]; then echo "Standalone exited early ($result)"; status=1; fi
    ;;
  mac-*)
    extracted/Shambika.app/Contents/MacOS/Shambika > standalone.log 2>&1 &
    pid=$!
    sleep 20
    kill -0 "$pid" || status=1
    kill "$pid" 2>/dev/null || true
    ;;
esac
exit "$status"
