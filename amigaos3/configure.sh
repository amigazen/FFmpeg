#!/bin/sh
# Configure FFmpeg for AmigaOS 3 with AC.  Run from an empty build directory.
# The default is shared .libraries; for static programs add
# --disable-shared --enable-static.  --enable-fast-unaligned needs a 68020:
# leave it out of a 68000 build, which cannot read a long at an odd address.
here=$(cd "$(dirname "$0")" && pwd)
cc="$here/ac-cc -c"
mkdir -p amigaos3 || exit 1
for f in posix pthread atomic malloc math shared/libs shared/program; do
  $cc -o amigaos3/$(basename $f).o "$here/$f.c" || exit 1
done
for l in avutil avcodec avformat avfilter avdevice swscale swresample postproc; do
  $cc -DLIB_$l -o amigaos3/libinit-$l.o "$here/shared/libinit.c" || exit 1
done
$cc -o amigaos3/start.o "$here/shared/start.s" &&
$cc -o amigaos3/fpcr.o "$here/fpcr.s" &&
"$here/ac-ar" rcs amigaos3/libos3.a amigaos3/malloc.o amigaos3/posix.o \
  amigaos3/pthread.o amigaos3/atomic.o amigaos3/math.o \
  amigaos3/fpcr.o || exit 1
"$here/../configure" \
  --enable-cross-compile --target-os=amigaos3 --arch=m68k \
  --cc="$here/ac-cc" --ld="$here/ac-cc" --ar="$here/ac-ar" --ranlib=true \
  --nm=true --strip=true --host-cc=cc --pkg-config=false \
  --disable-autodetect --disable-inline-asm --disable-doc \
  --disable-debug --disable-network --enable-pthreads --disable-w32threads \
  --disable-os2threads --disable-stripping --disable-runtime-cpudetect \
  --enable-shared --disable-static --enable-fast-unaligned \
  --enable-hardcoded-tables \
  --extra-libs="-L$PWD/amigaos3 -los3" "$@" || exit 1
# The programs print this line: leave this computer's folders out of it.
sed -e "/FFMPEG_CONFIGURATION/{s#--extra-libs='[^']*'##;s#=/[^ \"]*/\(ac-[a-z]*\)#=\1#g;}" \
  config.h > config.h.new && mv config.h.new config.h
