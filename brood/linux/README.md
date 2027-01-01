# Linux installer for Brood Swarm v40

See [README.txt](README.txt) for player instructions. The published binary uses the v40 tag plus the Linux SDL VSync fix in this checkout. The release tag stays at the Windows hotfix revision.

Build in a disposable Ubuntu 24.04 x86-64 environment with this checkout at /src, initialized submodules, and empty /build and /pkg paths. The SDL fix is already applied in this checkout. Keep private Settlers II files outside /pkg.

```bash
cd /src
git submodule update --init --recursive
sudo apt install libboost-nowide-dev build-essential cmake ninja-build git libboost-test-dev libboost-locale-dev libboost-iostreams-dev libboost-filesystem-dev libboost-program-options-dev libsdl2-dev libsdl2-mixer-dev libcurl4-openssl-dev libbz2-dev liblua5.3-dev gettext libminiupnpc-dev libgl-dev xvfb xauth xdotool x11-apps libgl1-mesa-dri python3 python3-tk ca-certificates pkg-config libpng-dev libsamplerate0-dev
cmake -G Ninja -B /build -S /src -DRTTR_REVISION=bf224500f0f9ad7a55459fd2a67a0addedeaf0df -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE="-O2 -DNDEBUG" -DCMAKE_INSTALL_PREFIX=/pkg -DRTTR_USE_SYSTEM_LIBS=ON -DRTTR_BUILD_UPDATER=OFF -DRTTR_ENABLE_WERROR=OFF -DRTTR_ENABLE_OPTIMIZATIONS=OFF -DBUILD_TESTING=ON -DRTTR_GAMEDIR=S2
ninja -C /build s25client drivers
cmake -DCMAKE_INSTALL_DO_STRIP=1 -P /build/libs/cmake_install.cmake
for f in /build/extras/{audio,video}Drivers/SDL*/cmake_install.cmake; do
    cmake -DCMAKE_INSTALL_DO_STRIP=1 -P "$f"
done
cp -r /build/share /src/LICENSE* /pkg/
cp -L /usr/lib/x86_64-linux-gnu/libboost_{filesystem,nowide,program_options,iostreams}.so.1.83.0 /pkg/lib/
cp /usr/share/doc/libboost1.83-dev/copyright /pkg/LICENSES/boost-copyright.txt
git diff v40 HEAD -- libs/s25main/CMakeLists.txt libs/s25main/drivers/VideoDriverWrapper.cpp > /pkg/linux-vsync.patch
echo "https://github.com/KristianHlavaty/s25clientBrood/tree/$(git rev-parse HEAD)/brood/linux" > /pkg/SOURCE.txt
cd /src/brood/linux
bash package.sh /pkg "$PWD/required.json" "$PWD/dist"
```

The revision flag above is pinned for v40 reproduction. Update it and the package version for future releases. The archive and its SHA-256 file are written to dist.

## Tests

With your own DATA and GFX under /original/S2 in the disposable environment, run the following from the build environment.

```bash
set -e
mkdir -p /testroot
ln -s /original/S2/{DATA,GFX} /pkg/share/s25rttr/RTTR /testroot/
export RTTR_BROOD_TEST_ROOT=/testroot
export RTTR_BROOD_WORKER_MAPPING=/src/brood/runtime-mapping.tsv
export RTTR_BROOD_WORKER_FRAMES=/src/brood/runtime-frames.tsv
cd /build
for suite in simple integration lua network UI mapGenerator; do
    ninja "Test_$suite"
    mkdir -p "/profiles/$suite"
    RTTR_USERDATA_DIR="/profiles/$suite" "bin/Test_$suite" --report_level=short
done
```
