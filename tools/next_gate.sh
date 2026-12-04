#!/bin/sh
# next_gate.sh [<stable ref>]: run before every build of prkl-next.
#
# The patches replace the application only. The FPGA core and the firmware of
# the Wi-Fi module stay those of the official firmware the stable line sits
# on. This script fails when the tree no longer says so:
#   - an FPGA image of the C64 Ultimate differs from the stable line's;
#   - the identification a Wi-Fi module firmware reports differs from the
#     stable line's.
# It also prints, to be read, how the protocol between the application and
# the module differs from the stable line.
#
# The stable line is the ref prkl-1.2.1, or the one given.

BASE=${1:-prkl-1.2.1}
cd "$(git rev-parse --show-toplevel)" || exit 2
git rev-parse --verify --quiet "$BASE^{commit}" >/dev/null || {
    echo "next_gate: no such ref: $BASE"; exit 2; }

FPGA_IMAGES="external/u64e2_50t.bit external/u64e2_100t.bit"
# u64ctrl is the module of the C64 Ultimate, and the header the loaders of the
# patches compare the module's answer with. The two under software/wifi are
# the modules of the other products.
IDENT_HEADERS="software/u64ctrl/main/rpc_dispatch.h
software/wifi/raw_u64/main/rpc_dispatch.h
software/wifi/raw_c3/main/rpc_dispatch.h"
PROTOCOL_HEADERS="software/u64ctrl/main/rpc_calls.h
software/wifi/raw_u64/main/rpc_calls.h"

failed=0

ident() { # the three identification values in a header read from stdin
    sed -n 's/^#define[[:space:]]\{1,\}\(IDENT_MAJOR\|IDENT_MINOR\|IDENT_STRING\)[[:space:]]\{1,\}\(.*[^[:space:]]\)[[:space:]]*$/\1 \2/p' | sort
}

echo "next_gate: tree $(git rev-parse --short=10 HEAD) against $BASE $(git rev-parse --short=10 "$BASE")"
echo
echo "FPGA images of the C64 Ultimate"
for f in $FPGA_IMAGES; do
    want=$(git rev-parse --verify --quiet "$BASE:$f")
    have=$([ -f "$f" ] && git hash-object "$f")
    if [ -n "$want" ] && [ "$want" = "$have" ]; then
        echo "  ok    $f  $(sha256sum "$f" | cut -c1-16)..."
    else
        echo "  FAIL  $f  differs from $BASE (here ${have:-missing}, there ${want:-missing})"
        failed=1
    fi
done

echo
echo "Identification of the Wi-Fi module firmware"
for f in $IDENT_HEADERS; do
    want=$(git show "$BASE:$f" 2>/dev/null | ident)
    have=$([ -f "$f" ] && ident < "$f")
    if [ -n "$want" ] && [ "$want" = "$have" ]; then
        echo "  ok    $f  $(echo "$have" | tr '\n' ' ')"
    else
        echo "  FAIL  $f"
        echo "          here:  $(echo "${have:-missing}" | tr '\n' ' ')"
        echo "          there: $(echo "${want:-missing}" | tr '\n' ' ')"
        failed=1
    fi
done

echo
echo "Protocol between application and module, against $BASE (to be read)"
for f in $PROTOCOL_HEADERS; do
    if git diff --quiet "$BASE" -- "$f"; then
        echo "  $f: no difference"
    else
        echo "  $f:"
        git --no-pager diff "$BASE" -- "$f" | sed 's/^/    /'
    fi
done

echo
if [ $failed -ne 0 ]; then
    echo "next_gate: FAILED. This tree is not the application on the official core and module. Do not build."
    exit 1
fi
echo "next_gate: passed."
