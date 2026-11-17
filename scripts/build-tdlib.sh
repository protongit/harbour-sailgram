#!/bin/bash
# Cross-compile TDLib (official Telegram library) and rlottie (Lottie renderer
# for animated TGS stickers) for the Sailfish target, install into the target
# and copy artifacts into the app project.
set -e
WORKSPACE=/home/user/Proyectos/SailfishOS
TD=$WORKSPACE/tdlib
APP=$WORKSPACE/harbour-sailgram
TARGET=SailfishOS-5.1.0.11-aarch64
SFDK="sg docker -c"

if [ ! -d "$TD" ]; then
    git clone --depth 1 https://github.com/tdlib/td "$TD"
fi
if [ ! -d "$WORKSPACE/rlottie" ]; then
    git clone --depth 1 https://github.com/Samsung/rlottie "$WORKSPACE/rlottie"
fi

# Dependencies in the target (idempotent).
sg docker -c "cd $WORKSPACE/harbour-saildice && DOCKER_HOST=unix:///var/run/docker.sock ~/SailfishOS/bin/sfdk tools target package-install $TARGET openssl-devel zlib-devel" || true

mkdir -p "$TD/build"
sg docker -c "cd $WORKSPACE/harbour-saildice && DOCKER_HOST=unix:///var/run/docker.sock ~/SailfishOS/bin/sfdk -c target=$TARGET build-shell bash -c 'cd $TD/build && cmake -DCMAKE_BUILD_TYPE=Release -DTD_ENABLE_JNI=OFF .. && cmake --build . --target tdjson -j\$(nproc)'"

# rlottie
mkdir -p "$WORKSPACE/rlottie/build"
sg docker -c "cd $WORKSPACE/harbour-saildice && DOCKER_HOST=unix:///var/run/docker.sock ~/SailfishOS/bin/sfdk -c target=$TARGET build-shell bash -c 'cd $WORKSPACE/rlottie/build && cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON -DLOTTIE_MODULE=OFF .. && cmake --build . -j\$(nproc)'"

mkdir -p "$APP/tdlib/include/td/telegram" "$APP/tdlib/lib"
cp "$TD/td/telegram/td_json_client.h" "$APP/tdlib/include/td/telegram/"
cp "$TD/build/td/telegram/tdjson_export.h" "$APP/tdlib/include/td/telegram/"
cp -a "$TD/build/libtdjson.so"* "$APP/tdlib/lib/"

# Install into the build target so qmake/rpm can find it (like libsodium in
# harbour-ncpasswords). Direct target modification persists across builds.
TROOT=/srv/mer/targets/$TARGET.default
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker cp $APP/tdlib/lib/libtdjson.so sailfish-sdk-build-engine_user:$TROOT/usr/lib64/"
for f in "$APP"/tdlib/lib/libtdjson.so.*; do
    sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker cp $f sailfish-sdk-build-engine_user:$TROOT/usr/lib64/"
done
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker exec sailfish-sdk-build-engine_user bash -c 'mkdir -p $TROOT/usr/include/td/telegram'"
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker cp $APP/tdlib/include/td/telegram/td_json_client.h sailfish-sdk-build-engine_user:$TROOT/usr/include/td/telegram/"
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker cp $APP/tdlib/include/td/telegram/tdjson_export.h sailfish-sdk-build-engine_user:$TROOT/usr/include/td/telegram/"

# rlottie into the target
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker cp $WORKSPACE/rlottie/build/librlottie.so.0.2 sailfish-sdk-build-engine_user:$TROOT/usr/lib64/"
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker exec sailfish-sdk-build-engine_user bash -c 'ln -sf librlottie.so.0.2 $TROOT/usr/lib64/librlottie.so; ln -sf librlottie.so.0.2 $TROOT/usr/lib64/librlottie.so.0; mkdir -p $TROOT/usr/include/rlottie'"
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker cp $WORKSPACE/rlottie/inc/rlottie.h sailfish-sdk-build-engine_user:$TROOT/usr/include/rlottie/"
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker cp $WORKSPACE/rlottie/inc/rlottiecommon.h sailfish-sdk-build-engine_user:$TROOT/usr/include/rlottie/"
echo "TDLib + rlottie artifacts installed into the target"