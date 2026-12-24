# FFreeplay

A media player for AmigaOS 3 on the FFmpeg libraries in this tree. It plays
films and sound from files: whatever `avformat` and `avcodec` can read.

It has run on Kickstart 3.1 in FS-UAE, with Workbench 3.1 and OS 3.9 disks,
never on a real Amiga.

## Needs

- Kickstart 3.1 and a 68020 or better. In practice a fast 68030 for small
  films. FFmpeg's sound decoders use 64-bit multiplications, which a 68060
  has to emulate, so sound will be slow there.
- `avutil`, `swresample`, `swscale`, `avcodec` and `avformat.library` in
  `LIBS:`, about 15 MB, and as much memory.

It uses these where it finds them:

| What | With | Without |
|---|---|---|
| Picture | a window on a high or true colour screen (`cybergraphics.library`, also Picasso96's) | its own screen: 256 colours on AGA, 16 greys on ECS |
| Sound | `ahi.device`, unit 0 | `audio.device`, 8 bit stereo; also when AHI's preferences name a mode that does not work |
| Controls | ReAction: play, stop, position, time, volume | a plain window with the menus |

## Use

    FFreeplay [FILE] [FULLSCREEN] [NATIVE] [GREY] [PLAIN] [NOVIDEO] [NOAUDIO]
         [PAULA] [VOLUME n] [PUBSCREEN name] [ONCE] [STATS] [BENCH seconds]

`NATIVE` uses the Amiga chips even with a graphics card, `GREY` shows greys,
`PLAIN` leaves ReAction out, `PAULA` leaves AHI out, `ONCE` quits at the end.
`STATS` prints what was shown, dropped and late. `BENCH` only measures
decoding. `FULLSCREEN`, `NATIVE`, `GREY`, `PLAIN`, `PAULA`, `VOLUME` and
`PUBSCREEN` are also tool types. A file can be dropped on the window.

| Key | |
|---|---|
| Space | play, pause |
| Esc | stop |
| Left, right | 10 seconds back, forward |
| Up, down | volume |
| Return | full screen |
| Q | quit |

The ARexx port is `FFREEPLAY`: `OPEN file`, `PLAY`, `PAUSE`, `TOGGLE`, `STOP`,
`SEEK seconds`, `SKIP seconds`, `VOLUME 0-100`, `FULLSCREEN`, `QUIT`;
`STATUS`, `POSITION`, `DURATION`, `FILE` and `INFO` answer in `RESULT`.

`FFreeplay.cd` is the catalog description for translations.

## Build

    make BUILD=directory-of-the-FFmpeg-build        # makes $BUILD/FFreeplay
    make BUILD=... testtools                        # for tests/run.py

The name is `NAME` in `player.h`; the ARexx port's is in `rexx.c`.

## How it works

Four tasks. The reader fills a queue of packets for each stream, the sound
task decodes and plays, the picture task decodes and converts into a ring of
four pictures, the main task shows them and looks after the window. Sound has
the highest priority, then the reader, the window, and decoding pictures.

The sound is the clock (`audio.c`). A picture that is late is not converted;
one more than 0.2 s late makes the decoder go on at the next key picture.

Costly things done here rather than by FFmpeg or the system:

- Sound is not resampled, only halved where the hardware can't go so fast.
- Pictures are scaled to the nearest pixel, by code made for the width at hand
  (`convert.c`).
- For a 15, 16 or 32 bit graphics card, YUV becomes its own pixels at once
  (`card.s`), and these are copied straight into its memory.
- MPEG-1, MPEG-2 and Motion JPEG use a faster, less exact inverse DCT
  (`../libavcodec/m68k/fast_idct.S`). A block is at most one level off, and
  this adds up only until the next key picture. MPEG-4 keeps the exact one, as
  its key pictures can be hundreds of pictures apart.
- On AGA a pixel is 16 * brightness + one of 15 tints, straight from YUV
  (`rows.s`), and goes to the bitplanes directly (`c2p.s`).

## Speed

FS-UAE, 68030 at its "max" setting, own AGA screen, 12 and 10 second clips.
It is faster than any real 68030, and varies with the Mac's load.

| Film | Decoding alone | Playing |
|---|---|---|
| MPEG-4 320x240, 25/s, MP2 | 49/s | 293 of 300 shown, 7 ms off the sound on average |
| MPEG-1 352x288, 25/s, MP2 | 36 to 41/s | 170 to 175 of 250 shown, 64 ms off |
| Motion JPEG 160x120, 12/s | 28/s | 95 of 96 shown |

There were no gaps in the sound of the first two. On an emulated 16 bit
graphics card, 288 of 300 pictures of the MPEG-4 film and 61 of 250 of the
MPEG-1 film were shown. A picture of the MPEG-1 film takes about 20 ms to
decode and, on the card, 14 ms to convert, out of the 40 ms there are for it
and its sound.

## Tests

`tests/run.py` runs command lines on a copy of a system disk in FS-UAE and
prints their output; `tests/grab.c` saves the screen, `tests/key.c` presses keys, `tests/rtgscreen.c`
opens a true colour public screen for it.

Tested this way: all of the above formats, AAC, AC-3 and AIFF; both kinds of
screen, full screen and back; the ReAction and the plain window; AHI, Paula
and falling back to it; pause, seek, stop and volume; opening another file by
ARexx; memory given back at the end.

Not tested: ECS, the mouse on the controls and menus, dropping files, starting
from Workbench, tool types, catalogs, and listening to the sound.

## Limits

No network streams, no subtitles, no choice of sound track, no playlist.
