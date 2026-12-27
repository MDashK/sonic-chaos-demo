cd "$1" || exit 1
JOBS=2 bash vita/build.sh > /tmp/vb.log 2>&1 || { grep -i "error\|too close" /tmp/vb.log | head; tail -3 /tmp/vb.log; exit 1; }
grep -i "warning" /tmp/vb.log | sort | uniq -c | head; tail -3 /tmp/vb.log; bash vita/package.sh; ls -la --time-style=long-iso ~/.cache/sonicchaos-vita/eboot.bin
