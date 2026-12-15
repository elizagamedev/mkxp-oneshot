#!/bin/bash
# Cross-compile Ruby 2.5.9 (static, no extensions) for PS Vita.
# Needs: VitaSDK, a native ruby 2.5 as BASERUBY, bison 3.4 on PATH (see README).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${RUBY_SRC:?set RUBY_SRC to a ruby v2_5_9 checkout with ruby-2.5.9-vita.patch (next to this script) applied}
BUILD=${RUBY_BUILD:-$PWD/ruby-vita-build}
BASERUBY=${BASERUBY:-ruby}
# POSIX stubs the Vita lacks (see compat/vita_compat.c)
arm-vita-eabi-gcc -std=gnu11 -O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -c "$HERE/compat/vita_compat.c" -o "$HERE/compat/vita_compat.o"
arm-vita-eabi-ar rcs "$VITASDK/arm-vita-eabi/lib/libvitacompat.a" "$HERE/compat/vita_compat.o"
mkdir -p "$BUILD"; cd "$BUILD"
"$SRC/configure" --host=arm-vita-eabi --target=arm-vita-eabi --build=x86_64-pc-linux-gnu \
  --prefix="$VITASDK/arm-vita-eabi" --with-baseruby="$BASERUBY" \
  --disable-shared --enable-static --disable-install-doc --disable-rubygems \
  --with-static-linked-ext --disable-dln --without-gmp --with-out-ext='*' \
  ac_cv_func_dlopen=no ac_cv_func_fork=no ac_cv_func_vfork=no ac_cv_func_fork_works=no \
  ac_cv_func_vfork_works=no ac_cv_func_waitpid=yes \
  ac_cv_func_poll=no ac_cv_func_ppoll=no ac_cv_func_dup2=yes \
  ac_cv_func_pipe2=no ac_cv_func_memrchr=no ac_cv_header_elf_h=no ac_cv_header_sys_mman_h=no \
  LIBS="-lvitacompat -lpthread" \
  CFLAGS="-std=gnu11 -O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -Wno-error=incompatible-pointer-types -include $HERE/compat/vita_compat.h"
# No _FORTIFY_SOURCE / -fstack-protector: they add work to every call in the VM
# loop, and the interpreter is what limits the frame rate on busy maps
XCF="XCFLAGS=-fno-strict-overflow -fvisibility=hidden -fexcess-precision=standard -DRUBY_EXPORT"
make -j"$(nproc)" "$XCF" libruby-static.a
# Encodings are built as relocatable "extensions" (-fPIC): the Vita ELF converter rejects
# GOT-relative relocations, so build them as plain static code.
make -j"$(nproc)" "$XCF" CCDLFLAGS=
make install-nodoc
# Full encoding + transcoder tables (libruby-static.a only has a stub loader)
# (libenc and libtrans both contain e.g. big5.o: keep them apart)
T=$(mktemp -d)
mkdir "$T/enc" "$T/trans"
cp enc/encinit.o "$T/"
(cd "$T/enc" && arm-vita-eabi-ar x "$BUILD/enc/libenc.a" && for f in *.o; do mv "$f" "enc_$f"; done)
(cd "$T/trans" && arm-vita-eabi-ar x "$BUILD/enc/libtrans.a" && for f in *.o; do mv "$f" "trans_$f"; done)
rm -f "$VITASDK/arm-vita-eabi/lib/libruby-enc.a"
arm-vita-eabi-ar rcs "$VITASDK/arm-vita-eabi/lib/libruby-enc.a" "$T/encinit.o" "$T"/enc/*.o "$T"/trans/*.o
rm -r "$T"
