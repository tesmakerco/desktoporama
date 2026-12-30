#!/bin/bash
# Every case, five at a time. usage: all.sh OUT_DIR [CASE...]
here=$(cd "$(dirname "$0")" && pwd); out=$1; shift
[ $# -gt 0 ] || set -- lock nolock off killed hung away stop idle film quiet settings switch portal portalold portallink
printf '%s\n' "$@" | xargs -P 5 -I{} sh -c "'$here/nest.sh' '$out/{}' '$here/case.sh' {} 2>/dev/null || echo '{}: FAILED'" | grep -E '^[a-z]+: ' | sort | tee "$out.txt"
! grep -q FAIL "$out.txt"
