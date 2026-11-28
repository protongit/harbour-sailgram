#!/bin/bash
# Cross-compile TDLib (official Telegram library) and rlottie (Lottie renderer
# for animated TGS stickers) for the Sailfish target, install into the target
# and copy artifacts into the app project.
set -e
WORKSPACE=${WORKSPACE:-$HOME/Proyectos/SailfishOS}
TD=${TD:-$WORKSPACE/tdlib}
APP=${APP:-$WORKSPACE/harbour-sailgram}
RLOTTIE=${RLOTTIE:-$WORKSPACE/rlottie}
TARGET=${SFOS_TARGET:-SailfishOS-5.1.0.11-aarch64}
SFDK_PROJECT=${SFDK_PROJECT:-$APP}
ENGINE=${SFOS_ENGINE:-sailfish-sdk-build-engine_$(id -un)}

if [ ! -d "$TD" ]; then
    git clone --depth 1 https://github.com/tdlib/td "$TD"
fi
if [ ! -d "$RLOTTIE" ]; then
    git clone --depth 1 https://github.com/Samsung/rlottie "$RLOTTIE"
fi
if [ ! -d "$SFDK_PROJECT/.sfdk" ]; then
    echo "Falta $SFDK_PROJECT/.sfdk. Ejecuta 'sfdk config target=$TARGET' en el proyecto una vez." >&2
    exit 1
fi

# Dependencies in the target (idempotent).
sg docker -c "cd $SFDK_PROJECT && DOCKER_HOST=unix:///var/run/docker.sock ~/SailfishOS/bin/sfdk tools target package-install $TARGET openssl-devel zlib-devel" || true

mkdir -p "$TD/build"
sg docker -c "cd $SFDK_PROJECT && DOCKER_HOST=unix:///var/run/docker.sock ~/SailfishOS/bin/sfdk -c target=$TARGET build-shell bash -c 'cd $TD/build && cmake -DCMAKE_BUILD_TYPE=Release -DTD_ENABLE_JNI=OFF .. && cmake --build . --target tdjson -j\$(nproc)'"

# rlottie
mkdir -p "$RLOTTIE/build"
sg docker -c "cd $SFDK_PROJECT && DOCKER_HOST=unix:///var/run/docker.sock ~/SailfishOS/bin/sfdk -c target=$TARGET build-shell bash -c 'cd $RLOTTIE/build && cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON -DLOTTIE_MODULE=OFF .. && cmake --build . -j\$(nproc)'"

mkdir -p "$APP/tdlib/include/td/telegram" "$APP/tdlib/lib"
cp "$TD/td/telegram/td_json_client.h" "$APP/tdlib/include/td/telegram/"
cp "$TD/build/td/telegram/tdjson_export.h" "$APP/tdlib/include/td/telegram/"
cp -a "$TD/build/libtdjson.so"* "$APP/tdlib/lib/"

# Install into the build target so qmake/rpm can find it (like libsodium in
# harbour-ncpasswords). Direct target modification persists across builds.
TROOT=/srv/mer/targets/$TARGET.default
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker cp $APP/tdlib/lib/libtdjson.so $ENGINE:$TROOT/usr/lib64/"
for f in "$APP"/tdlib/lib/libtdjson.so.*; do
    sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker cp $f $ENGINE:$TROOT/usr/lib64/"
done
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker exec $ENGINE bash -c 'mkdir -p $TROOT/usr/include/td/telegram'"
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker cp $APP/tdlib/include/td/telegram/td_json_client.h $ENGINE:$TROOT/usr/include/td/telegram/"
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker cp $APP/tdlib/include/td/telegram/tdjson_export.h $ENGINE:$TROOT/usr/include/td/telegram/"

# rlottie into the target
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker cp $RLOTTIE/build/librlottie.so.0.2 $ENGINE:$TROOT/usr/lib64/"
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker exec $ENGINE bash -c 'ln -sf librlottie.so.0.2 $TROOT/usr/lib64/librlottie.so; ln -sf librlottie.so.0.2 $TROOT/usr/lib64/librlottie.so.0; mkdir -p $TROOT/usr/include/rlottie'"
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker cp $RLOTTIE/inc/rlottie.h $ENGINE:$TROOT/usr/include/rlottie/"
sg docker -c "DOCKER_HOST=unix:///var/run/docker.sock docker cp $RLOTTIE/inc/rlottiecommon.h $ENGINE:$TROOT/usr/include/rlottie/"
echo "TDLib + rlottie artifacts installed into the target"