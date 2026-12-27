#!/bin/bash
# tools/all.sh name:frames:every ...    original against port, pictures and state, one scenario after the other (two processes);
# start two of these for the whole list. Results in win/out/test/<name>/res.txt
cd "$(dirname "$0")/.."; export TMO=${TMO:-200}
for q in "$@"; do n=${q%%:*}; rm -f win/out/test/$n/[op]/*.bin; { bash tools/bench.sh $q </dev/null 2>&1 | grep "exit [^0]"; python tools/cmp.py $n | cut -c1-150; } > win/out/test/$n/res.txt 2>&1; rm -f win/out/test/$n/[op]/*.bin; done
