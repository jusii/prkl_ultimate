#!/bin/sh
# next_gate.sh [<stable ref>]: run before every build of prkl-next (build.sh
# does when this file exists).
#
# The patches replace the application only. The FPGA core and the firmware of
# the Wi-Fi module stay those of the official firmware the stable line sits
# on. This script fails when the tree no longer says so:
#   - an FPGA image of the C64 Ultimate differs from the stable line's;
#   - the Wi-Fi module version the loaders of the patches require differs
#     from the stable line's.
# It also prints, to be read: the identification in upstream's module sources
# beside the stable line's, and how the protocol between the application and
# the module differs from the stable line.
#
# The stable line is the ref prkl-1.2.1, or the one given.

BASE=${1:-prkl-1.2.1}
cd "$(git rev-parse --show-toplevel)" || exit 2
git rev-parse --verify --quiet "$BASE^{commit}" >/dev/null || {
    echo "next_gate: no such ref: $BASE"; exit 2; }

FPGA_IMAGES="external/u64e2_50t.bit external/u64e2_100t.bit"
LOADER=software/application/update_u2p/kickstart_u64ii.cc
# u64ctrl is the module of the C64 Ultimate; the two under software/wifi are
# the modules of the other products.
MODULE=software/u64ctrl/main
OTHER_MODULES="software/wifi/raw_u64/main software/wifi/raw_c3/main"

failed=0

required() { # "major.minor" the loader read from stdin requires, empty when it has no constants
    tr -d '\r' | awk '
        $1 == "#define" && $2 == "REQUIRED_ESP32_MAJOR" { major = $3 }
        $1 == "#define" && $2 == "REQUIRED_ESP32_MINOR" { minor = $3 }
        END { if (major != "" && minor != "") print major "." minor }'
}

ident() { # "major.minor (string)" of a module header read from stdin
    tr -d '\r' | awk '
        $1 == "#define" && $2 == "IDENT_MAJOR" { major = $3 }
        $1 == "#define" && $2 == "IDENT_MINOR" { minor = $3 }
        $1 == "#define" && $2 == "IDENT_STRING" { $1 = ""; $2 = ""; sub(/^ +/, ""); string = $0 }
        END { if (major != "") print major "." minor " " string }'
}

changes() { # the lines a diff adds and removes, without the file names
    grep '^[+-]' | grep -v '^+++ \|^--- ' | sort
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
echo "Wi-Fi module version the loaders require"
have=$([ -f "$LOADER" ] && required < "$LOADER")
want=$(git show "$BASE:$LOADER" 2>/dev/null | required)
from="its loader"
if [ -z "$want" ]; then
    # A stable line from before the loader had its own constants: there it
    # required the version in the module's source.
    want=$(git show "$BASE:$MODULE/rpc_dispatch.h" 2>/dev/null | ident | cut -d' ' -f1)
    from="its module source, which its loader compared with"
fi
if [ -n "$have" ] && [ "$have" = "$want" ]; then
    echo "  ok    $have, as on $BASE (from $from)"
else
    echo "  FAIL  here ${have:-not found in $LOADER}, $BASE has ${want:-none} (from $from)"
    failed=1
fi

echo
echo "Identification in the module sources (information)"
for d in $MODULE $OTHER_MODULES; do
    have=$([ -f "$d/rpc_dispatch.h" ] && ident < "$d/rpc_dispatch.h")
    want=$(git show "$BASE:$d/rpc_dispatch.h" 2>/dev/null | ident)
    echo "  $d"
    echo "          here:  ${have:-missing}"
    echo "          $BASE: ${want:-missing}"
done

echo
echo "Protocol between application and module, against $BASE (information)"
f=$MODULE/rpc_calls.h
if git diff --quiet "$BASE" -- "$f"; then
    echo "  $f: no difference"
else
    echo "  $f:"
    git --no-pager diff "$BASE" -- "$f" | sed 's/^/    /'
fi
mine=$(git --no-pager diff "$BASE" -- "$f" | changes)
for d in $OTHER_MODULES; do
    f=$d/rpc_calls.h
    theirs=$(git --no-pager diff "$BASE" -- "$f" | changes)
    if [ -z "$theirs" ]; then
        echo "  $f: no difference"
    elif [ -z "$(printf '%s\n' "$theirs" | grep -vxF -e "$mine")" ]; then
        echo "  $f: changes that are all among those above"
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
