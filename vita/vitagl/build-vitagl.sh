#!/bin/bash
# Rebuild vitaGL (the vdpm package's commit) with shared, recyclable render
# targets and install it over the vdpm copy.
#
# Why: the stock package gives every framebuffer object its own GXM render
# target. The GPU driver allows 48 (one is the display's), and OneShot draws
# into more bitmaps than that (window contents, text, ...). The 49th
# sceGxmBeginScene then fails and vitaGL crashes in update_scissor_test
# (seen on hardware as C2-12828-1 when opening the in-game menu).
# SHARED_RENDERTARGETS=2 shares targets between same-size framebuffers and
# recycles the oldest when all are taken; the patch makes a framebuffer
# whose recycled target was released fetch a new one instead of beginning a
# scene without one.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${VITAGL_SRC:-$PWD/vitaGL}
[ -d "$SRC" ] || git clone https://github.com/Rinnegatamante/vitaGL.git "$SRC"
cd "$SRC"
git checkout a226645aa83088ec6824b3e2c695c9bdf5b51217
git apply "$HERE/vitagl-a226645-rt.patch"
# LOG_ERRORS=1: GPU errors go to the console log, which Vita crash dumps keep
make NO_DEBUG=1 SHARED_RENDERTARGETS=2 LOG_ERRORS=1 -j"$(nproc)"
cp libvitaGL.a "$VITASDK/arm-vita-eabi/lib/libvitaGL.a"
cp source/vitaGL.h "$VITASDK/arm-vita-eabi/include/vitaGL.h"
