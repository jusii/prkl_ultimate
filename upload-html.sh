#!/bin/sh

# Upload html/index.html and the two scripts its BASIC editor loads to
# /Flash/html/ on the device.
#
# SoftPatch (kickstart) only loads ultimate.app into RAM; it doesn't
# touch the flash filesystem, so any changes to the web UI do NOT
# appear after a SoftPatch boot. This script ships the new HTML over
# FTP so the on-device web server picks it up.
#
# Persistence: survives reboots and SoftPatches. A full FlashPatch
# update will overwrite it with whatever HTML is bundled in the
# update binary.

DEFAULT_IP=192.168.0.64

# use IP from command-line, otherwise the default
IP=${1:-$DEFAULT_IP}

set -e

# The scripts first, so the page is only replaced once what it loads is there
for f in special.js cbm_prg_studio.js index.html; do
    curl -T html/$f ftp://$IP/Flash/html/$f
done

echo "Uploaded special.js, cbm_prg_studio.js, index.html -> ftp://$IP/Flash/html/"
echo "Refresh your browser at http://$IP/ to see changes."
