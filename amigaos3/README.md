# FFmpeg for AmigaOS 3 with AC

`ffmpeg`, `ffprobe` and seven shared libraries, built with AC for the 68020
and later. They have run on Kickstart 3.1 and 3.2 in FS-UAE, never on a real
Amiga.

    mkdir build && cd build && ../amigaos3/configure.sh && make -j8

The default is shared libraries and threads. `configure.sh --disable-shared
--enable-static` makes static programs. Other options go to FFmpeg's
`configure`: `--disable-everything --enable-decoder=...` makes it smaller.

| Library | Size | Opens |
|---|---|---|
| `avutil.library` | 0.9 MB | the system's maths libraries |
| `swresample.library`, `swscale.library` | 0.1, 0.4 MB | avutil |
| `avcodec.library` | 11 MB | avutil, swresample |
| `avformat.library` | 2.4 MB | avcodec and its libraries |
| `avfilter.library` | 4.1 MB | all but avdevice |
| `avdevice.library` | 44 KB | avfilter, avformat |

The programs are 305 KB and 145 KB. `../player` has a media player, FFreeplay. The split and the build order follow
the older `ffmpeg-amigasharedlibraries` port. That one uses OS4 interfaces;
these libraries have a 68k jump table.

## Files

| File | What it is |
|---|---|
| `ac-cc`, `ac-ar` | gcc-style drivers for AC, A68k and alink (`AC_HOME`, `AC_CPU`, `AC_MATH`, `AC_NDK`, `AC_TIMEOUT`; `AC_SYMBOLS=1` keeps symbols) |
| `configure.sh` | configures FFmpeg; run it in an empty build directory |
| `ac_shared.py`, `shared/` | make a `.library` and its link library; library and program start-up |
| `slots/` | the jump table order of each library |
| `pthread.c`, `atomic.c` | the threads calls FFmpeg makes, on exec and dos |
| `posix.c`, `malloc.c`, `math.c`, `fpcr.s`, `include/` | files, memory and floating point set-up |
| `patches/` | two FFmpeg changes, already applied in this tree |
| `../libavcodec/m68k`, `../libswscale/m68k` | assembler for the 68020: IDCT (exact, and a fast one with `-idct fastm68k`), MPEG-1 coefficients, motion compensation, pixel copies, MPEG audio synthesis, YUV to RGB24 |
| `emu.py` | runs a build on a real Kickstart in FS-UAE |
| `tests/` | `threads.c`, `open.c` (opens and expunges each library), `where.c` with `where.py` (what each task is doing) |
| `survey.sh`, `gaps.py`, `runtests.sh` | what AC rejects, and FFmpeg's own library tests on m68krun |

## Library calls

Arguments stay on the stack, as in any AC or SAS/C call. A program links
`NAME.lib`, where each function is

    _av_malloc:  move.l _AVUtilBase,a0
                 jmp    -N(a0)

so varargs, 64-bit, floating point and structure results need nothing
special. There are no register arguments, so the libraries cannot be called
through `#pragma libcall`.

- Slots: the four standard vectors, `enter` (-30) and `leave` (-36), two
  reserved, then the functions, in the order of `slots/NAME.txt`. **Once a
  library is released, only add names at the end of that file.** A new
  exported function is added there by the build.
- A program calls `enter` after opening a library and `leave` before closing
  it. `shared/program.c` does that around `main()`.
- Programs share a library's code and its data. FFmpeg's few globals, such as
  the log level and callback, are therefore common to all running programs.
- Memory that passes between libraries comes from avutil's `av_malloc`.
- `abort()` in a library stops the calling task for good.

## File names

A name with a prefix that is no FFmpeg protocol is a file, as in
`DH0:Films/a.mpg` (`libavformat/avio.c`). For a volume called like a protocol
(`data:`) write `file:data:a.mpg`.

## Threads

A thread is a dos process with a 256 KB stack (`FF_THREAD_STACK`); a program's
main stack is 512 KB. A mutex is a signal semaphore. A condition variable is a
list of waiting tasks, changed under a brief `Forbid()`. No thread library is
needed.

## Floating point

`math.c` works round two faults in the system's libraries:

- In the 3.1 ROMs of the A1200, A4000 and CD32, `IEEESPMul` and `IEEESPDiv`
  jump into a table and crash on a machine without an FPU. SetPatch does not
  fix them. They are replaced by double-precision calls there.
- With an FPU the libraries set different rounding modes and precisions when
  opened. Each task sets the FPU to double precision, round to nearest.

## Testing

    amigaos3/emu.py --rom KICKSTART --system DIR --file in.wav build \
        'ffmpeg -nostdin -i in.wav -c:a flac out.flac' --keep out

`--system` needs SetPatch and the mathieee libraries from the matching
Workbench disk. `emu.py` describes the CPU choices.

Results, compared byte for byte with a native build of the same source:

- Kickstart 3.1, 68030 and 68882: 21 conversions (PCM, ADPCM, FLAC, MP2, AC-3,
  MPEG-4, MPEG-1, H.261, MJPEG, GIF, BMP, PPM, filters, scaling, resampling)
  and AAC encoding are identical. MPEG-4 and MPEG-1 need `-threads 1` on the
  native side, which otherwise cuts the picture into slices.
- Kickstart 3.2, same CPU: FLAC, MPEG-4, MP2, AC-3 and resampling are
  identical. AAC differs by a few bytes, because 3.2's
  `mathieeedoubtrans.library` rounds differently; with 3.1's it is identical.
- Kickstart 3.2, 68020 without FPU: MPEG-4 and MP2 are identical. Audio
  encoders are very slow there.
- `tests/threads.c` and `tests/open.c` pass; closing the libraries gives all
  memory back.

All of this is in FS-UAE. Nothing has run on a real Amiga yet.

## Known limits

- `pipe:` does not work: there is no `dup()`.
- The assembler and `--enable-fast-unaligned` in `configure.sh` need a 68020.
- The fixed-point AAC and AC-3 decoders use 64-bit multiplications, which a
  68060 has to emulate.
- PNG and other zlib users are off (`--disable-autodetect`), as is networking.
  `ffplay` needs SDL.
- `error` prints AmigaOS errno numbers.
- AC reads `int x : n` bit-fields as unsigned.
- AC has no VLAs, hex floating constants, `#include_next` or statement
  expressions (`gaps.py`). No file in this configuration needs them.

AC bugs found by this port have a test each in `src/ac/src/unittest/probes`
(`make test-probes`).
