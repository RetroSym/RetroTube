#!/bin/sh
# Builds RetroTube (retrotube.exe, S60 3.2 SDK, gcce urel) and packs
# dist/RetroTube-<version>.sis (self-signed, ensymble simplesis, like RetroYTM native).
# Layout: this repo sits next to RetroYTM, retrotls, symbian-sdk and retrosend/tools in one folder
# (NOKIA below); override SDK / TOOLS / PY / ENS / RTLS in the environment otherwise.
# Every bldmake/abld run holds /tmp/symbian-build.lock (one toolchain, 7.5 GB RAM).
set -e
cd "$(dirname "$0")"
NOKIA=$(cd ../.. && pwd)
SDK=${SDK:-$NOKIA/symbian-sdk}
TOOLS=${TOOLS:-$NOKIA/retrosend/tools}
PY=${PY:-$TOOLS/mamba/py27/bin/python2}
ENS=${ENS:-$TOOLS/ensymble/src/ensymble.py}
VERSION=$(sed -n 's/^#define RT_VERSION "\([0-9.]*\)".*/\1/p' symbian/app.hrh)
echo "RetroTube $VERSION"

B=build/fp2
rm -rf "$B"; mkdir -p "$B"
cp -r group symbian core data gpu "$B/"
# OpenGL ES 2.0 and the sensor server come from the Belle SDK; their import libraries go into the 3.2 SDK once
BELLE=${BELLE:-$NOKIA/symbian-s60v3-toolchain/belle_sdk/epoc32}
mkdir -p "$B/gl"
cp -r "$BELLE/include/egl" "$B/gl/EGL"; cp -r "$BELLE/include/gles2" "$B/gl/GLES2"
if [ -d "$BELLE/include/khr" ]; then cp -r "$BELLE/include/khr" "$B/gl/KHR"; fi
cp "$BELLE"/include/khronos_types.h "$BELLE"/include/sensrv*.h "$B/gl/"
for l in libegl:libegl libGLESv2:libglesv2 sensrvclient:sensrvclient sensrvutil:sensrvutil; do for v in "" "{000a0000}"; do
  d="$SDK/s60_32/epoc32/release/armv5/lib/${l#*:}$v.dso"; [ -f "$d" ] || cp "$BELLE/release/armv5/lib/${l%:*}$v.dso" "$d"
done; done
rm -rf "$B/symbian/service_test"
RTLS=${RTLS:-$NOKIA/retrotls}
cp "$RTLS/core/rtls.h" "$B/symbian/"
EPOCROOT=$SDK/s60_32/
rm -f "${EPOCROOT}epoc32/release/gcce/urel/retrotube.exe"      # no old one after a failed build
(
  export EPOCROOT
  export PATH=$SDK/gnupoc-bin:$SDK/csl-gcc/bin:$PATH
  cd "$B/group"
  flock /tmp/symbian-build.lock sh -c 'bldmake bldfiles && abld build -k gcce urel' >../build.log 2>&1
) || true
rel="${EPOCROOT}epoc32/release/gcce/urel"; z="${EPOCROOT}epoc32/data/z"
if grep -v "Unhandled parameter ignorenoncallable" "$B/build.log" | grep -qE "\*\*\*|error:|Error:|undefined reference" || [ ! -f "$rel/retrotube.exe" ]; then
  echo "build failed:"; grep -E "\*\*\*|error|Error|undefined" "$B/build.log" | head -60; exit 1
fi
mkdir -p "$B/out"
"$SDK/csl-gcc/bin/mifconv" "$B/out/retrotube_icon.mif" /c32 gfx/retrotube.svg >"$B/mifconv.log" 2>&1 || { cat "$B/mifconv.log"; exit 1; }
cp "$rel/retrotube.exe" "$z/resource/apps/retrotube.rsc" "$z/private/10003a3f/import/apps/retrotube_reg.rsc" "$B/out/"
echo "retrotube.exe: $(wc -c <"$B/out/retrotube.exe") bytes"
sh ./pack_sis.sh "$VERSION"
