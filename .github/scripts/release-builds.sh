#!/usr/bin/env bash
# Shambika release builds: build, package and stress-test one platform.
#   release-builds.sh <linux-x64|windows-x64|mac-universal> <build|test|validate>
# Packages (no release, no tag): Shambika-<target>.zip/.tar.gz in the workspace.
set -euo pipefail
target="$1"
phase="$2"
root=build/AmbikaPlugin_artefacts/Release
cfg=(-S plugin -B build -DBUILD_TESTING=ON)
runner=()
exe=""
case "$target" in
  linux-x64)     gen=(-G Ninja -DCMAKE_BUILD_TYPE=Release); runner=(xvfb-run -a -s "-screen 0 1920x1200x24") ;;
  windows-x64)   gen=(-G "Visual Studio 17 2022" -A x64); exe=".exe" ;;
  mac-universal) gen=(-G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=10.15) ;;
  *) echo "unknown target $target"; exit 2 ;;
esac
bin() { # path of a console test binary
  local name="$1"
  local f
  f=$(find build -type f \( -name "$name" -o -name "$name.exe" \) -path "*Release*" | head -1)
  [ -n "$f" ] || f=$(find build -type f \( -name "$name" -o -name "$name.exe" \) | head -1)
  echo "$f"
}

if [ "$phase" = build ]; then
  cmake "${cfg[@]}" "${gen[@]}"
  # Record the actual native package configuration, including the selected
  # direct-output kernels whose option names are retained for A/B builds.
  for flag in AMBIKA_ENABLE_AVX2_BATCH AMBIKA_CPU_FAST_PATHS AMBIKA_EXPERIMENTAL_THREE_DIRECT_SRC AMBIKA_EXPERIMENTAL_FUSED_DIRECT_SRC; do
    grep -Fx "$flag:BOOL=ON" build/CMakeCache.txt | tee -a native-build-flags.log
  done
  cmake --build build --config Release --parallel 3
  mkdir -p dist
  cp LICENSE dist/
  case "$target" in
    linux-x64)
      cp -a "$root/VST3/Shambika.vst3" "$root/LV2/Shambika.lv2" "$root/Standalone/Shambika" dist/
      readelf -h dist/Shambika.vst3/Contents/x86_64-linux/Shambika.so | grep ELF64
      tar -C dist -czf Shambika-linux-x64.tar.gz .
      ;;
    windows-x64)
      cp -r "$root/VST3/Shambika.vst3" dist/
      cp "$root/Standalone/Shambika.exe" dist/
      file dist/Shambika.vst3/Contents/x86_64-win/Shambika.vst3 | grep -F 'PE32+'
      7z a -tzip Shambika-windows-x64.zip ./dist/* > /dev/null
      ;;
    mac-universal)
      ditto "$root/VST3/Shambika.vst3" dist/Shambika.vst3
      ditto "$root/AU/Shambika.component" dist/Shambika.component
      ditto "$root/Standalone/Shambika.app" dist/Shambika.app
      for b in dist/Shambika.vst3 dist/Shambika.component dist/Shambika.app; do
        x=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$b/Contents/Info.plist")
        lipo "$b/Contents/MacOS/$x" -verify_arch arm64 x86_64
        codesign --verify --deep --strict "$b"
      done
      ditto -c -k --sequesterRsrc dist Shambika-mac-universal.zip
      ;;
  esac
  exit 0
fi

vst3="$(pwd)/$root/VST3/Shambika.vst3"
if [ "$target" = windows-x64 ]; then
  # The extra host, stress and validator invocations must load what ships.
  package_dir=$(mktemp -d "$(pwd)/windows-package-$phase.XXXXXX")
  7z x -y "-o$package_dir" Shambika-windows-x64.zip >/dev/null
  vst3="$package_dir/Shambika.vst3"
  test -f "$vst3/Contents/x86_64-win/Shambika.vst3"
  sha256sum Shambika-windows-x64.zip "$vst3/Contents/x86_64-win/Shambika.vst3" \
    "$package_dir/Shambika.exe" | tee "package-$phase-hashes.log"
fi
status=0
run() { # name, command...: log to <name>.log, remember a failure, keep going
  local name="$1"; shift
  echo "::group::$name"
  if "$@" > "$name.log" 2>&1; then echo "PASS $name" | tee -a summary.log; else echo "FAIL $name" | tee -a summary.log; status=1; fi
  tail -n 40 "$name.log"
  echo "::endgroup::"
}

if [ "$phase" = test ]; then
  # The whole CTest suite (engine, filters, presets, VST3 host checks, UI).
  run ctest ${runner[@]+"${runner[@]}"} ctest --test-dir build -C Release --output-on-failure --timeout 1500
  host=$(bin ambika_plugin_host_test)
  if [ "$target" = windows-x64 ]; then
    run packaged-factory "$host" "$vst3" --program-check
    run packaged-nrpn-state "$host" "$vst3" --nrpn-state
    # An older host falls through to its general test on an unknown switch.
    grep -Fq 'PASS: immediate reopen matches post-publication stereo samples' packaged-nrpn-state.log || status=1
  fi
  ui=$(bin ambika_ui_test)
  preset=$(bin ambika_preset_test)
  # Heavier stress than CTest's: every rate 44.1-192 kHz x buffer 16-2048,
  # full polyphony on all parts and cards, extreme automation, state and
  # load/unload cycles; then a long soak and the preset audit.
  run release-stress ${runner[@]+"${runner[@]}"} "$host" "$vst3" --release-stress 3
  run instance-stress ${runner[@]+"${runner[@]}"} "$host" "$vst3" --instance-stress
  run soak ${runner[@]+"${runner[@]}"} "$host" "$vst3" --soak 120
  run preset-audit env AMBIKA_AUDIT=1 ${runner[@]+"${runner[@]}"} "$preset"
  for mode in release-layout release-interactions clipboard; do
    run "ui-$mode" ${runner[@]+"${runner[@]}"} "$ui" "--$mode"
  done
  exit "$status"
fi

test "$phase" = validate
# pluginval at its strictest, every rate and buffer size.
case "$target" in
  linux-x64)     pv_zip=pluginval_Linux.zip;   pv=./pluginval ;;
  windows-x64)   pv_zip=pluginval_Windows.zip; pv=./pluginval.exe ;;
  mac-universal) pv_zip=pluginval_macOS.zip;   pv=./pluginval.app/Contents/MacOS/pluginval ;;
esac
curl -fsSL -o pv.zip "https://github.com/Tracktion/pluginval/releases/latest/download/$pv_zip"
unzip -o -q pv.zip
pvargs=(--strictness-level 10 --timeout-ms 1800000 --verbose
        --sample-rates 44100,48000,88200,96000,176400,192000
        --block-sizes 16,32,64,128,256,512,1024,2048)
run pluginval-vst3 ${runner[@]+"${runner[@]}"} "$pv" "${pvargs[@]}" --validate "$vst3"
case "$target" in
  linux-x64)
    # LV2: discoverable and described (lilv), then loads in pluginval when it
    # hosts LV2.
    run lv2-info env LV2_PATH="$(pwd)/$root/LV2" lv2info https://github.com/phaos2000/shambika
    run pluginval-lv2 ${runner[@]+"${runner[@]}"} "$pv" "${pvargs[@]}" --validate "$(pwd)/$root/LV2/Shambika.lv2"
    result=0
    timeout 30s ${runner[@]+"${runner[@]}"} "$root/Standalone/Shambika" > standalone.log 2>&1 || result=$?
    if [ "$result" = 124 ]; then echo "PASS standalone" | tee -a summary.log; else echo "FAIL standalone ($result)" | tee -a summary.log; status=1; fi
    ;;
  mac-universal)
    mkdir -p ~/Library/Audio/Plug-Ins/Components
    ditto "$root/AU/Shambika.component" ~/Library/Audio/Plug-Ins/Components/Shambika.component
    killall -9 AudioComponentRegistrar 2>/dev/null || true
    for i in 1 2 3 4 5 6; do auval -a 2>&1 | grep -q 'Shb1' && break; sleep 5; done
    run auval auval -strict -v aumu Shb1 Akvs
    run pluginval-au "$pv" "${pvargs[@]}" --validate ~/Library/Audio/Plug-Ins/Components/Shambika.component
    "$root/Standalone/Shambika.app/Contents/MacOS/Shambika" > standalone.log 2>&1 &
    pid=$!; sleep 20
    if kill -0 "$pid"; then echo "PASS standalone" | tee -a summary.log; kill "$pid"; else echo "FAIL standalone" | tee -a summary.log; status=1; fi
    ;;
  windows-x64)
    SHAMBIKA_PACKAGE_DIR="$(cygpath -w "$package_dir")" powershell -NoProfile -Command '$p = Start-Process -FilePath ([IO.Path]::Combine($env:SHAMBIKA_PACKAGE_DIR,"Shambika.exe")) -PassThru; Start-Sleep -Seconds 20; $p.Refresh(); if ($p.HasExited) { exit 1 } else { Stop-Process -Id $p.Id; exit 0 }' \
      && echo "PASS standalone" | tee -a summary.log || { echo "FAIL standalone" | tee -a summary.log; status=1; }
    ;;
esac
exit "$status"
