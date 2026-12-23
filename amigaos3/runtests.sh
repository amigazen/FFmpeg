#!/bin/sh
# Run FFmpeg's libavutil/libavcodec self-tests, built by AC, on m68krun and
# compare with the same program built by the host compiler.
# Usage (in the build directory): runtests.sh NATIVE_BUILD_DIR lib/test...
here=$(cd "$(dirname "$0")" && pwd); nat=$1; shift
run=${M68KRUN:-$here/../../TCC/src/ac/build/host-tools/m68krun}
inc="-I. -Isrc -I$here/../compat/atomics/dummy -DHAVE_AV_CONFIG_H"
mkdir -p tst
for l in libavutil libavcodec; do rm -f tst/$l.a; "$here/ac-ar" rcs tst/$l.a $l/*.o; done
one() {
  l=${1%/*}; t=${1#*/}; o=tst/$t
  "$here/ac-cc" $inc -o $o src/$l/tests/$t.c tst/libavcodec.a tst/libavutil.a amigaos3/posix.o -lm > $o.log 2>&1 ||
    { echo "NOLINK $t: $(grep -m2 -oE "undefined symbol '[^']*'|error: .*" $o.log | tr '\n' ' ')"; return; }
  printf 'run\nquit\n' | $run -c ${CPU:-68020} -t ${LIMIT:-3000000000} $o > $o.out 2> $o.err
  (cd "$nat" && $l/tests/$t < /dev/null) > $o.exp 2> $o.experr; rc=$?
  end=$(tail -1 $o.out); sed '$d' $o.out > $o.got
  case $end in
    "exit rc=$rc "*"sp=ok"*) ;;
    *) echo "FAIL   $t: native rc=$rc, 68k: $end $(tail -1 $o.err | cut -c1-110)"; return;;
  esac
  if cmp -s $o.got $o.exp; then echo "PASS   $t ($(wc -l < $o.exp | tr -d ' ') lines) $end"
  else echo "DIFF   $t: $(diff $o.got $o.exp | sed -n 2,3p | cut -c1-90 | tr '\n' ' ')"; fi
}
for x; do one $x & n=$((${n:-0}+1)); [ $((n % 8)) = 0 ] && wait; done; wait
