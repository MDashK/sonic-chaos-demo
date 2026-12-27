cd "$1" || exit 1; export B=$HOME/.cache/sonicchaos-padtest; mkdir -p $B; rm -f $B/src/host.o $B/src/padtest.o
JOBS=3 X="$2" bash vita/build.sh > /tmp/vt.log 2>&1 || { grep -i "error\|too close" /tmp/vt.log | head; tail -3 /tmp/vt.log; exit 1; }
tail -2 /tmp/vt.log; cp $B/eboot.bin "$1/win/out/eboot_test.bin"; cp $B/sonicchaos.elf /tmp/test.elf
