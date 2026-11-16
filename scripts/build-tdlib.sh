#!/bin/bash
# Cross-compile TDLib (official Telegram library) for the Sailfish target and
# copy the artifacts into the app project (tdlib/include, tdlib/lib).
set -e
WORKSPACE=/home/user/Proyectos/SailfishOS
TD=$WORKSPACE/tdlib
APP=$WORKSPACE/harbour-sailgram
TARGET=SailfishOS-5.1.0.11-aarch64
SFDK="sg docker -c"

if [ ! -d "$TD" ]; then
    git clone --depth 1 https://github.com/tdlib/td "$TD"
fi

# Dependencies in the target (idempotent).
sg docker -c "cd $WORKSPACE/harbour-saildice && DOCKER_HOST=unix:///var/run/docker.sock ~/SailfishOS/bin/sfdk tools target package-install $TARGET openssl-devel zlib-devel" || true

mkdir -p "$TD/build"
sg docker -c "cd $WORKSPACE/harbour-saildice && DOCKER_HOST=unix:///var/run/docker.sock ~/SailfishOS/bin/sfdk -c target=$TARGET build-shell bash -c 'cd $TD/build && cmake -DCMAKE_BUILD_TYPE=Release -DTD_ENABLE_JNI=OFF .. && cmake --build . --target tdjson -j\$(nproc)'"

mkdir -p "$APP/tdlib/include/td/telegram" "$APP/tdlib/lib"
cp "$TD/td/telegram/td_json_client.h" "$APP/tdlib/include/td/telegram/"
cp "$TD/td/telegram/tdjson_export.h" "$APP/tdlib/include/td/telegram/"
cp -a "$TD/build/libtdjson.so"* "$APP/tdlib/lib/"
echo "TDLib artifacts copied to $APP/tdlib"