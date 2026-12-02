#!/usr/bin/env python3
"""Pack and check a .txp: the firmware application without a bitstream, for MultiCore.

    txp_pack.py pack --app ultimate.app --values tools/txp_prkl.json
                     --version 1.2.1s2p20 --commit <git commit> --out Prkl_1.2.1s2p20.txp
    txp_pack.py check Prkl_1.2.1s2p20.txp [--app-in Prkl_FlashPatch_1.2.1s2p20.ue2] [--print]

The MultiCore boot host (Jondalar/TRX64U-MultiCore) starts the application of a
.txp on the vendor bitstream the user already has. The format is the one of its
spec T271, "The file as decided". Little endian:

    0   magic "TRXTXP01"
    8   u32 length of everything after this header
    12  records { u32 type, u32 length, value }, back to back, each once, in this order:
          1  manifest     compact JSON, keys sorted
          3  application  the .app without its 12-byte header

`pack` takes the application from the .app the build makes, not from the .bin:
the two differ in filler bytes between sections, and the patches carry the .app.
The values that do not come from the build (name, author, the firmware it is
based on, the bitstreams it runs on, the Wi-Fi module version) are in a JSON file.

`check` reads a file back and applies every rule the host refuses a file by.
"""

import argparse
import hashlib
import json
import re
import struct
import sys

MAGIC = b"TRXTXP01"
RECORD_MANIFEST = 1
RECORD_APP = 3
FORMAT = 1
APP_ADDRESS = 0x30000        # where the application is loaded and started
APP_MAX = 0x400000           # the host stages at most 4 MiB
APP_HEADER = 12              # { load, length, run } in front of a .app

# Every key of the manifest, and what its value is.
MANIFEST_KEYS = {
    "format": int,
    "name": str,
    "version": str,
    "author": str,
    "base": dict,
    "bits": list,
    "app_size": int,
    "app_sha256": str,
    "app_load": int,
    "app_entry": int,
    "app_commit": str,
    "esp_version": str,
    "esp_tested": str,
}
# The values `pack` takes from the JSON file; the rest come from the build.
VALUE_KEYS = ("name", "author", "base", "bits", "esp_version", "esp_tested")

HEX8 = re.compile(r"^[0-9a-f]{8}$")
HEX40 = re.compile(r"^[0-9a-f]{40}$")
HEX64 = re.compile(r"^[0-9a-f]{64}$")
ESP_VERSION = re.compile(r"^[0-9]+\.[0-9]+$")


class TxpError(Exception):
    pass


def app_payload(app):
    """The application of a .app file: its bytes without the header, checked against it."""
    if len(app) < APP_HEADER:
        raise TxpError("the .app is shorter than its header")
    load, length, run = struct.unpack_from("<III", app, 0)
    payload = app[APP_HEADER:]
    if load != APP_ADDRESS or run != APP_ADDRESS:
        raise TxpError("the .app loads at 0x%X and starts at 0x%X, not 0x%X" % (load, run, APP_ADDRESS))
    if len(payload) != (length + 3) & ~3:
        raise TxpError("the .app holds %d bytes, its header says %d" % (len(payload), length))
    if len(app) != len(payload) + APP_HEADER:
        raise TxpError("the .app has bytes behind its application")
    return payload


def manifest_problems(manifest):
    """What is wrong with a manifest by itself, as a list of sentences."""
    problems = []
    if not isinstance(manifest, dict):
        return ["the manifest is not a JSON object"]
    for key, kind in MANIFEST_KEYS.items():
        if key not in manifest:
            problems.append("manifest: '%s' is missing" % key)
        elif not isinstance(manifest[key], kind) or isinstance(manifest[key], bool):
            problems.append("manifest: '%s' is not %s" % (key, kind.__name__))
    for key in manifest:
        if key not in MANIFEST_KEYS:
            problems.append("manifest: unknown key '%s'" % key)
    if problems:
        return problems

    if manifest["format"] != FORMAT:
        problems.append("manifest: format %d, the host knows %d" % (manifest["format"], FORMAT))
    for key in ("name", "version", "author"):
        if not manifest[key]:
            problems.append("manifest: '%s' is empty" % key)
    base = manifest["base"]
    if sorted(base) != ["product", "version"] or not all(isinstance(v, str) and v for v in base.values()):
        problems.append("manifest: 'base' is not {product, version}")
    if not manifest["bits"]:
        problems.append("manifest: no 'bits' entry, so no core can fit")
    for entry in manifest["bits"]:
        if not isinstance(entry, dict) or sorted(entry) != ["idcode", "sha256"]:
            problems.append("manifest: a 'bits' entry is not {idcode, sha256}")
        elif not (isinstance(entry["idcode"], str) and HEX8.match(entry["idcode"])):
            problems.append("manifest: idcode %r is not eight lower-case hex digits" % (entry["idcode"],))
        elif not (isinstance(entry["sha256"], str) and HEX64.match(entry["sha256"])):
            problems.append("manifest: the sha256 of bitstream %s is not 64 lower-case hex digits" % entry["idcode"])
    if not HEX64.match(manifest["app_sha256"]):
        problems.append("manifest: 'app_sha256' is not 64 lower-case hex digits")
    if not HEX40.match(manifest["app_commit"]):
        problems.append("manifest: 'app_commit' is not a full git commit")
    for key in ("app_load", "app_entry"):
        if manifest[key] != APP_ADDRESS:
            problems.append("manifest: '%s' is %d, the host takes %d (0x%X) only" % (key, manifest[key], APP_ADDRESS, APP_ADDRESS))
    if not 0 < manifest["app_size"] <= APP_MAX:
        problems.append("manifest: 'app_size' %d is not between 1 and %d" % (manifest["app_size"], APP_MAX))
    for key in ("esp_version", "esp_tested"):
        if not ESP_VERSION.match(manifest[key]):
            problems.append("manifest: '%s' %r is not a version like 1.14" % (key, manifest[key]))
    return problems


def build(app, values, version, commit):
    """The bytes of a .txp for the given .app file."""
    payload = app_payload(app)
    manifest = {key: values[key] for key in VALUE_KEYS if key in values}
    unknown = [key for key in values if key not in VALUE_KEYS]
    if unknown:
        raise TxpError("the values file has keys the packer does not take: %s" % ", ".join(unknown))
    manifest.update({
        "format": FORMAT,
        "version": version,
        "app_size": len(payload),
        "app_sha256": hashlib.sha256(payload).hexdigest(),
        "app_load": APP_ADDRESS,
        "app_entry": APP_ADDRESS,
        "app_commit": commit,
    })
    problems = manifest_problems(manifest)
    if problems:
        raise TxpError("; ".join(problems))
    # The application names the commit it was built from; a manifest that names
    # another one would be wrong about what is inside.
    if commit[:7].encode() not in payload:
        raise TxpError("the application does not carry commit %s: it was built from another one, "
                       "or the build could not ask git" % commit[:8])
    text = json.dumps(manifest, sort_keys=True, separators=(",", ":")).encode()
    body = struct.pack("<II", RECORD_MANIFEST, len(text)) + text
    body += struct.pack("<II", RECORD_APP, len(payload)) + payload
    return MAGIC + struct.pack("<I", len(body)) + body


def parse(data):
    """(manifest, manifest text, application, problems) of the bytes of a .txp."""
    problems = []
    if data[:8] != MAGIC:
        raise TxpError("wrong magic: %r, not %r" % (data[:8], MAGIC))
    if len(data) < 12:
        raise TxpError("the file ends inside its header")
    (length,) = struct.unpack_from("<I", data, 8)
    if length != len(data) - 12:
        raise TxpError("the header says %d bytes follow, the file has %d" % (length, len(data) - 12))

    records = []
    at = 12
    while at < len(data):
        if at + 8 > len(data):
            raise TxpError("a record header is cut off at byte %d" % at)
        kind, size = struct.unpack_from("<II", data, at)
        at += 8
        if at + size > len(data):
            raise TxpError("record %d says %d bytes, the file ends after %d" % (kind, size, len(data) - at))
        records.append((kind, data[at:at + size]))
        at += size
    kinds = [kind for kind, _ in records]
    if kinds != [RECORD_MANIFEST, RECORD_APP]:
        raise TxpError("the records are %s, not manifest (1) then application (3), each once" % kinds)

    text, app = records[0][1], records[1][1]
    try:
        manifest = json.loads(text.decode("utf-8"))
    except (UnicodeDecodeError, ValueError) as error:
        raise TxpError("the manifest is not JSON: %s" % error)
    problems += manifest_problems(manifest)
    if problems:
        return manifest, text, app, problems

    if manifest["app_size"] != len(app):
        problems.append("'app_size' is %d, the application record has %d bytes" % (manifest["app_size"], len(app)))
    found = hashlib.sha256(app).hexdigest()
    if manifest["app_sha256"] != found:
        problems.append("'app_sha256' is %s, the application record has %s" % (manifest["app_sha256"], found))
    if len(app) % 4:
        problems.append("the application is not padded to 4 bytes")
    # What the packer writes; the host takes any valid JSON.
    if text != json.dumps(manifest, sort_keys=True, separators=(",", ":")).encode():
        problems.append("the manifest is not compact JSON with sorted keys")
    return manifest, text, app, problems


def command_pack(args):
    with open(args.app, "rb") as f:
        app = f.read()
    with open(args.values, encoding="utf-8") as f:
        values = json.load(f)
    data = build(app, values, args.version, args.commit)
    _, _, _, problems = parse(data)
    if problems:
        raise TxpError("; ".join(problems))
    with open(args.out, "wb") as f:
        f.write(data)
    print("%s: %d bytes" % (args.out, len(data)))


def command_check(args):
    with open(args.file, "rb") as f:
        data = f.read()
    manifest, text, app, problems = parse(data)
    if args.app_in and not problems:
        with open(args.app_in, "rb") as f:
            holder = f.read()
        # A patch holds the whole .app: its header, then the application.
        at = holder.find(app)
        header = struct.unpack_from("<III", holder, at - APP_HEADER) if at >= APP_HEADER else None
        if header is None:
            problems.append("the application is not inside %s" % args.app_in)
        elif header[0] != APP_ADDRESS or header[2] != APP_ADDRESS or (header[1] + 3) & ~3 != len(app):
            problems.append("no .app header in front of the application inside %s" % args.app_in)
        else:
            print("application: byte for byte the one inside %s (offset %d, behind its .app header)"
                  % (args.app_in, at))
    if args.print:
        print(json.dumps(manifest, sort_keys=True, indent=2))
    if problems:
        for problem in problems:
            print("REFUSED: %s" % problem)
        return 1
    print("%s: OK. %d bytes; magic %s; manifest %d bytes; application %d bytes, sha256 %s; "
          "load and entry 0x%X; %s %s, format %d"
          % (args.file, len(data), MAGIC.decode(), len(text), len(app), manifest["app_sha256"],
             manifest["app_load"], manifest["name"], manifest["version"], manifest["format"]))
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    commands = parser.add_subparsers(dest="command", required=True)
    pack = commands.add_parser("pack", help="write a .txp")
    pack.add_argument("--app", required=True, help="the .app file of the application")
    pack.add_argument("--values", required=True, help="JSON file with the fixed manifest values")
    pack.add_argument("--version", required=True)
    pack.add_argument("--commit", required=True, help="the git commit the application was built from")
    pack.add_argument("--out", required=True)
    check = commands.add_parser("check", help="read a .txp back and apply the host's rules")
    check.add_argument("file")
    check.add_argument("--app-in", help="a patch file that must hold the same application")
    check.add_argument("--print", action="store_true", help="print the manifest")
    args = parser.parse_args(argv)
    try:
        return command_pack(args) if args.command == "pack" else command_check(args)
    except (TxpError, OSError) as error:
        print("%s: %s" % ("REFUSED" if args.command == "check" else "txp_pack", error), file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
