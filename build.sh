#!/usr/bin/env bash
set -e

git submodule init
git submodule update

TARGETS=("${@:-kickstart}")

# In prkl, "all" means "both spiffy patches" — the upstream all (esp32+u64ii)
# isn't a release artifact for us.
for i in "${!TARGETS[@]}"; do
    [ "${TARGETS[$i]}" = "all" ] && TARGETS[$i]="spiffy"
done

# The build asks git for the commit it puts into the firmware. In a git
# worktree the repository's data is outside this folder, so the container gets
# that folder too, read only.
GIT_DATA=$(git rev-parse --path-format=absolute --git-common-dir)
GIT_MOUNT=()
case "$GIT_DATA" in
    "$(pwd)"/*) ;;
    *) GIT_MOUNT=(-v "$GIT_DATA":"$GIT_DATA":ro) ;;
esac

docker run --rm -v "$(pwd)":/__w "${GIT_MOUNT[@]}" ghcr.io/gideonz/riscv:latest make "${TARGETS[@]}"

VERSION=$(sed -n 's/^#define[[:space:]]\+APPL_VERSION_NUMBER[[:space:]]\+"\([^"]*\)".*/\1/p' software/application/versions.h | head -n 1)

# Each patch comes as .ue2 and as .cfw: the same loader, the .cfw with the
# product header that units with the larger FPGA require.
for t in "${TARGETS[@]}"; do
    for ext in ue2 cfw; do
        case "$t" in
            kickstart|spiffy)
                [ -f kickstart.$ext ] && mv -f kickstart.$ext "Prkl_SoftPatch_${VERSION}.$ext"
                ;;
        esac
        case "$t" in
            kickburn|spiffy)
                [ -f kickburn.$ext ] && mv -f kickburn.$ext "Prkl_FlashPatch_${VERSION}.$ext"
                ;;
        esac
        # The full updater also rewrites the FPGA, the Wi-Fi module and the
        # ROMs. It is a development tool, not a release file.
        case "$t" in
            u64ii)
                [ -f update.$ext ] && mv -f update.$ext "INTERNAL_Prkl_FullUpdate_${VERSION}.$ext"
                ;;
        esac
    done
done

echo "Built version: $VERSION"
ls -la Prkl_*_"${VERSION}".* INTERNAL_Prkl_*_"${VERSION}".* 2>/dev/null || true
