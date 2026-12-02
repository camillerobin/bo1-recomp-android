#!/bin/bash
# Black Ops (Xbox 360) recompiled for Android, built on a Mac (Apple silicon):
# what setup/setup.sh does on Linux, for --game bo1 (docs/BO1-BRINGUP.md).
#
#   tools/bo1/build_android.sh <disc image .iso> [--install]
#
# 1. reads default.xex and default_mp.xex out of the image (read-only) into bo/tu0
# 2. recompiles both (XenonRecomp, patched as patches/xenonrecomp-mw2.patch)
#    until the configuration converges (tools/bo1/recomp.sh)
# 3. builds the game code (libbo1game.so, libbo1mpgame.so) and its package
#    (out/bo1-game.apk), and the app (out/bo1-debug.apk)
# 4. with --install, installs both on the connected device (adb)
#
# Needs Homebrew's python@3.15, llvm, openjdk@17, cmake, ninja and
# android-commandlinetools with ndk;28.2.13676358, platforms;android-35,
# build-tools;35.0.0 and cmake;3.22.1. Everything it makes contains code from
# your copy of the game: keep it to your own devices.
set -euo pipefail
ISO=${1:?usage: build_android.sh <disc image> [--install]}
INSTALL=${2:-}
REPO=$(cd "$(dirname "$0")/../.." && pwd)
PY=/opt/homebrew/opt/python@3.15/bin/python3.15
SDK=/opt/homebrew/share/android-commandlinetools
NDK=$SDK/ndk/28.2.13676358
export JAVA_HOME=/opt/homebrew/opt/openjdk@17 GRADLE_USER_HOME=$REPO/.toolchain/gradle-home PYTHONUTF8=1
cd "$REPO"

if [ ! -x XenonRecomp/build/XenonRecomp/XenonRecomp ]; then
    COMMIT=$(sed -n 's/^XENON_COMMIT=//p' build.sh)
    [ -d XenonRecomp/.git ] || git clone -q -c core.autocrlf=false https://github.com/hedge-dev/XenonRecomp.git XenonRecomp
    git -C XenonRecomp checkout -q "$COMMIT"
    git -C XenonRecomp submodule update -q --init --recursive
    git -C XenonRecomp apply --reverse --check ../patches/xenonrecomp-mw2.patch 2>/dev/null || git -C XenonRecomp apply ../patches/xenonrecomp-mw2.patch
    cmake -S XenonRecomp -B XenonRecomp/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_COMPILER=/opt/homebrew/opt/llvm/bin/clang -DCMAKE_CXX_COMPILER=/opt/homebrew/opt/llvm/bin/clang++ \
        "-DCMAKE_CXX_FLAGS=-include cstdlib -DXENON_RECOMP_USE_ALIAS" > /dev/null
    cmake --build XenonRecomp/build --target XenonAnalyse XenonRecomp
fi

for xex in default default_mp; do
    [ -f bo/tu0/$xex.xex ] || $PY tools/xdvdfs.py "$ISO" bo/tu0 $xex.xex
    [ -f bo/tu0/$xex.pe ] || $PY tools/xexdump.py bo/tu0/$xex.xex bo/tu0/$xex.pe > /dev/null
done
[ "$(shasum -a 256 bo/tu0/default.xex | cut -d' ' -f1)" = 6027bd4fa4edc750fc60f544ef51feca766290f8a2785e91ebdda6368f281851 ] || { echo "default.xex is not the USA/Europe disc's"; exit 1; }
[ "$(shasum -a 256 bo/tu0/default_mp.xex | cut -d' ' -f1)" = b76de77a5b29994579f01d8bfd1f14bc902505dff366ced150851a0c8a7b17f5 ] || { echo "default_mp.xex is not the USA/Europe disc's"; exit 1; }

for t in bo1:bo1_switch_tables bo1mp:bo1mp_switch_tables; do
    title=${t%%:*}; tables=${t##*:}
    xex=default.xex; [ "$title" = bo1mp ] && xex=default_mp.xex
    if [ ! -f config/$tables.toml ]; then
        XenonRecomp/build/XenonAnalyse/XenonAnalyse bo/tu0/$xex config/$tables.toml > /dev/null
        MW2_TITLE=$title $PY tools/intext_switch_tables.py
    fi
    tools/bo1/recomp.sh $title
done

mkdir -p out/game-libraries/bo1/arm64-v8a
for title in bo1 bo1mp; do
    cmake -S . -B out/build-game-$title -G Ninja -DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
        -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-26 -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_CXX_FLAGS=-O3 -DMW2_TITLE=$title -DMW2_SPLIT=game -DMW2_LTO=OFF -DMW3_RECOMP_ONLY=ON -DMW3_LINK_PROBE=ON \
        -DMW2_ABI_RECORD=ON > /dev/null
    cmake --build out/build-game-$title --target ppc_recomp
    cp -f out/build-game-$title/lib${title}game.so out/game-libraries/bo1/arm64-v8a/
done

echo "sdk.dir=$SDK" > android/local.properties
[ -d third_party/libadrenotools/.git ] || bash android/fetch_deps.sh
(cd android && ./gradlew --no-daemon -q -Pgame=bo1 "-PgameLibraries=$REPO/out/game-libraries/bo1" :game:assembleDebug)
cp -f android/game/build/outputs/apk/debug/game-debug.apk out/bo1-game.apk
(cd android && ./gradlew --no-daemon -q :app:assembleBo1Tu0Debug)
cp -f "$(ls -t android/app/build/outputs/apk/bo1Tu0/debug/*.apk | head -1)" out/bo1-debug.apk
echo "built: out/bo1-debug.apk (the app) and out/bo1-game.apk (the game code)"

if [ "$INSTALL" = --install ]; then
    adb install -r out/bo1-debug.apk
    adb install -r out/bo1-game.apk
fi
