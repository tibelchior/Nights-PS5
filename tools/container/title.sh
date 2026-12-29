#!/bin/bash
# Inside the build container: compiles and links the title. The link recipe is the
# DiRT 3 port's (mihawk-99/PS5_Vulkan's title recipe).
set -euo pipefail
VOL=/build VK=/build/PS5_Vulkan PRE=/build/game-dirt3 OUT=/build/game-nights
ID=PPSA99821
export LLVM_CONFIG=/usr/bin/llvm-config PS5_PAYLOAD_SDK=$VK/.deps/native/ps5-payload-sdk
SDK=$PS5_PAYLOAD_SDK
RADV=$VK/.deps/native/radv-release
DXVK_LIB=$PRE/ps5-dxvk/all/libdxvk_ps5.a
DXVK_SRC=$PRE/ps5-src/dxvk
SDL_LIB=$PRE/ps5-deps/lib/libSDL3.a
for f in "$RADV/lib/libvulkan_radeon.ps5.a" "$VK/build/host/ps5-native-tool" "$DXVK_LIB" "$SDL_LIB"; do
    [ -e "$f" ] || { echo "missing $f: build the DiRT 3 port first" >&2; exit 2; }
done
if [ "$(uname -m)" != x86_64 ]; then  # clang's x86-64 builtins, kept in the volume
    d=$(clang --print-resource-dir)/lib/linux
    mkdir -p "$d" && cp "$VOL/crt-x86/libclang_rt.builtins-x86_64.a" "$d/"
fi
cd /work
OBJ=$OUT/obj LOG=$OUT/logs
mkdir -p "$OBJ/gen" "$OBJ/app" "$LOG"
rm -f "$LOG"/*.failed
CC=$SDK/bin/prospero-clang CXX=$SDK/bin/prospero-clang++

echo "== lifted code"
export CC OBJ LOG
sed 's#^#generated/lift/#' generated/lift/sources.txt | xargs -P "$(nproc)" -n 1 sh -c '
    o=$OBJ/gen/$(basename "$0" .c).o
    [ "$o" -nt "$0" ] && exit 0
    "$CC" -std=c11 -w -O2 -fno-strict-aliasing -frounding-math -ffp-contract=off -DRECOMP_TSO=1 \
        -Iruntime/include -Igenerated/lift/src -c "$0" -o "$o" > "$LOG/$(basename "$0").log" 2>&1 || { rm -f "$o"; : > "$LOG/$(basename "$0").failed"; }'

echo "== runtime, shims, platform"
for f in runtime/src/*.cpp shims/*.cpp shims/*/*.cpp platform/modules.cpp platform/ps5/*.cpp; do
    case $f in runtime/src/profiler_switch.cpp) continue ;; esac
    name=$(echo "${f%.cpp}" | tr / _)
    "$CXX" -std=gnu++20 -O2 -g -DNDEBUG -w -Drecomp_image_info=recomp_nights_image_info \
        -Iruntime/include -Ishims -Iplatform -Iplatform/ps5 -I"$RADV/include" \
        -isystem "$DXVK_SRC/include/native/directx" -isystem "$DXVK_SRC/include/native/windows" -isystem "$PRE/ps5-deps/include" \
        -c "$f" -o "$OBJ/app/$name.o" > "$LOG/$name.log" 2>&1 || : > "$LOG/$name.failed" &
done
wait
"$CC" -O2 -c ps5/ps5_link_compat.c -o "$OBJ/app/ps5_link_compat.o"
if ls "$LOG"/*.failed > /dev/null 2>&1; then
    for f in "$LOG"/*.failed; do n=$(basename "$f" .failed); echo "FAIL $n"; grep -m8 "error" "$LOG/$n.log" || true; done
    exit 1
fi
ls "$OBJ"/gen/*.o "$OBJ"/app/*.o | sed 's/.*/"&"/' > "$OBJ/objects.rsp"

echo "== link (title, with RADV)"
native=$VK/tooling/native
tool=$VK/build/host/ps5-native-tool
work=$OBJ/title
mkdir -p "$work/stubs"
cc() { PS5_PAYLOAD_SDK="$SDK" sh "$VK/tooling/prospero-clang18" "$@"; }
cc -std=c++20 -O2 -fno-exceptions -fno-rtti -c "$native/app_crt.cpp" -o "$work/app_crt.o"
stub() {
    cc -std=c11 -O2 -fPIC -c "$VK/$2" -o "$work/${1}_stub.o"
    "$SDK/bin/prospero-lld" --shared -soname "${1}.prx" -o "$work/stubs/${1}.so" "$work/${1}_stub.o"
}
stub libSceAgc vendor/ps5/sdk/stubs/agc_canary_link_stub.c
stub libSceAgcDriver vendor/ps5/sdk/stubs/agc_driver_canary_link_stub.c
(cd "$work" && "$SDK/bin/llvm-ar" x "$SDK/target/lib/libc.a" _setjmp.o)
"$CC" -O2 -Wall -c ps5/ps5_title_compat.c -o "$work/ps5_title_compat.o"
printf '{\n    local:\n' > "$work/compat-local.map"
for name in fnmatch isatty mkstemp readlink link symlink pathconf setsid vfork getresuid getresgid strdup strndup vasprintf asprintf __wrap_pthread_mutex_lock; do
    printf '        %s;\n' "$name" >> "$work/compat-local.map"
done
printf '};\n' >> "$work/compat-local.map"
source "$VK/tools/radv-link.sh"
radv_link_recipe "$VK" "$SDK" "$RADV/lib/libvulkan_radeon.ps5.a" || exit 2
"$SDK/bin/prospero-lld" "${radv_linker_script[@]}" --eh-frame-hdr "${radv_link_flags[@]}" \
    --wrap=fread --wrap=ftell --wrap=pthread_mutex_lock \
    --version-script "$native/app-symbols.map" --version-script "$work/compat-local.map" --exclude-libs=ALL \
    -e _start -o "$work/llvm-pie.elf" \
    "$work/app_crt.o" "$work/_setjmp.o" "$work/ps5_title_compat.o" @"$OBJ/objects.rsp" "$DXVK_LIB" "$SDL_LIB" \
    "$work/stubs/libSceAgc.so" "$work/stubs/libSceAgcDriver.so" \
    "${radv_link_inputs[@]}" \
    --as-needed "$SDK"/target/lib/*.so > "$LOG/link-title.log" 2>&1 ||
    { echo "title link failed:" >&2; grep -m30 "error\|referenced" "$LOG/link-title.log" >&2; exit 1; }
# The console's loader takes only these relocation types, and an import no module
# exports would be null at run time.
odd=$("$SDK/bin/llvm-readelf" -rW "$work/llvm-pie.elf" 2>/dev/null || llvm-readelf -rW "$work/llvm-pie.elf")
odd=$(echo "$odd" | awk '$3 ~ /^R_X86_64/ && $3 != "R_X86_64_RELATIVE" && $3 != "R_X86_64_GLOB_DAT" && $3 != "R_X86_64_JUMP_SLOT" {print $3, $5}' | sort | uniq -c)
[ -z "$odd" ] || { echo "relocations the console's loader may reject: $odd" >&2; exit 1; }
null_imports=$(comm -23 \
    <("$SDK/bin/llvm-nm" -D --undefined-only "$work/llvm-pie.elf" | awk '$1 == "U" { sub(/@.*/, "", $2); print $2 }' | sort -u) \
    <(for library in "$SDK"/target/lib/*.so "$work"/stubs/*.so; do
        case ${library##*/} in libkernel_sys.so | libScePosixForWebKit.so) continue ;; esac
        "$SDK/bin/llvm-nm" -D --defined-only "$library" 2>/dev/null | awk '{ print $NF }'
    done | sort -u))
[ -z "$null_imports" ] || { echo "imports no module exports (null at run time): $(echo $null_imports)" >&2; exit 1; }
"$tool" link --in "$work/llvm-pie.elf" --out "$work/eboot.elf" \
    --stub-dir "$SDK/target/lib" --stub "$work/stubs/libSceAgc.so" --stub "$work/stubs/libSceAgcDriver.so" \
    --module-sdk 0x02000009 --companion-sdk 0x08050001 --file-name eboot.elf > "$LOG/tool-link.log" 2>&1 ||
    { echo "title conversion failed: see $LOG/tool-link.log" >&2; tail "$LOG/tool-link.log" >&2; exit 1; }

app=/work/dist/$ID
rm -rf "$app/sce_sys"
mkdir -p "$app/sce_sys" "$app/sce_module" "$app/data"
"$tool" self --sign --in "$work/eboot.elf" --out "$app/eboot.bin" --magic 0x1D3D154F > "$LOG/tool-sign.log" 2>&1
"$tool" self --inspect --file "$app/eboot.bin" > /dev/null
cp ps5/title/param.json "$app/sce_sys/param.json"
# Tile and backgrounds: art/icon.png and art/wallpaper.png when present, else placeholders.
if [ -f art/icon.png ] && [ -f art/wallpaper.png ]; then
    (cd "$VK" && bash tools/prepare-assets.sh --icon /work/art/icon.png --background /work/art/wallpaper.png \
        --output-directory "$OUT/art") > "$LOG/art.log" 2>&1
    cp "$OUT/art/icon0.png" "$OUT/art/pic0.dds" "$OUT/art/pic1.dds" "$app/sce_sys/"
else
    cp "$VK/sce_sys/icon0.png" "$VK/sce_sys/pic0.dds" "$VK/sce_sys/pic1.dds" "$app/sce_sys/"
fi
(cd "$VK/runtime" && sha256sum --check --strict --quiet libc.prx.sha256)
cp "$VK/runtime/libc.prx" "$app/sce_module/libc.prx"
echo "title: $app ($(stat -c %s "$app/eboot.bin") bytes)"
