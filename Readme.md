prkl_ultimate
=============

Unofficial firmware for the Commodore 64 Ultimate. Also known as the "Prkl Patch". ⛧⚡

prkl is a fork of [Spiffy_Ultimate](https://github.com/spiffycrew/Spiffy_Ultimate), which is a fork of Gideon Zweijtzer's [1541ultimate](https://github.com/GideonZ/1541ultimate). It is not made, tested or supported by Gideon, by the Spiffy crew, by the Assembly64 team or by the maker of the machine.

This branch, `prkl-next`, is the next line of prkl: stable prkl with Gideon's Ultimate firmware **3.16** and his development after it merged in (`master` up to `09be05fd`, 28 December 2026), 592 commits newer than the code the official firmware 1.2.1 is built on. It is still installed as a patch on top of official 1.2.1 and keeps that firmware's FPGA core and Wi-Fi module firmware. The stable line is the branch [`prkl-1.2.1`](https://github.com/jusii/prkl_ultimate/tree/prkl-1.2.1). The older line on firmware 1.1.0 is the branch `prkl-1.1.0`; it is frozen.

This branch: **`1.2.1s2p27n1`**, prkl `1.2.1s2p27` on that newer base. It is the test line, not the stable release; the stable version is `1.2.1s2p27`. The name reads: official firmware `1.2.1`, Spiffy generation `2`, prkl build `27`, next build `1`.

What the new base brings, what works less well with the core and module of official 1.2.1, and how it was tested is in the release notes on the [Releases page](https://github.com/jusii/prkl_ultimate/releases). The rest of this Readme describes what prkl adds to the firmware, as on the stable branch.

> **Tested on one kind of machine only.** prkl 1.2.1 has only been run on the Commodore 64 Ultimate with the XC7A50T FPGA. The newer machines with the larger FPGA (XC7A100T, the ones that take `.cfw` files only) are **not tested**: nobody on the project has one.
>
> The **SoftPatch is safe to try** on any machine. It runs from RAM, writes nothing, and a power cycle brings back what was there. Its checks stop it before it starts anything if the machine does not match. The FlashPatch on an untested machine is at your own risk.
>
> If you try either patch on such a machine, please [report how it went](https://github.com/jusii/prkl_ultimate/issues). See [Files](#files) for what to include.

---

## What you get

prkl 1.2.1 is the official 1.2.1 firmware with the changes below. Everything else behaves as the official firmware does: the menus, the machine code monitor, the hex viewer, the USB keyboard and mouse support, the REST API.

It is installed as a small patch on top of an official 1.2.1 installation. It does not replace the FPGA core or the Wi-Fi module firmware.

### From Spiffy

- **SoftPatch and FlashPatch loaders** ("kickstart" and "kickburn"). The SoftPatch starts the firmware from RAM and writes nothing.
- **Hotkeys in every menu**: C=+X reset, C=+Z reboot, C=+B power cycle, C=+K power off. (Spiffy's firmware and prkl 1.1.0 had power off on C=+O; see below.) C=+J (swap joysticks), C=+L (log) and HOME / C=+HOME (go to / set the home directory) work in the main menu too.
- **A list of search services** instead of one fixed server, with an optional `server.json`. See [Search services](#search-services).
- **Custom branding** from an optional `branding.json`. See [Branding](#branding).
- **Trademarks removed** from the texts on screen. See [Branding](#branding).
- **Menu control with a joystick in either port.**
- **Smart mount**: the second time you open the same folder, "Mount Disk" is the first choice for a disk image, before "Run Disk".
- **Right arrow** opens a settings item. Long file extensions are kept when a name is shortened. Choice boxes take the same keys and joystick moves as the menus.
- **"C64U Model" can be changed** (Starlight, Founders, ...), which selects the light pattern at start.
- **More flash protection**: the code that unlocks the protected flash areas is not in the firmware at all.
- Memory leak fixes, a heap display for developers, a licence page on the device.

### From prkl

- **Web page additions**: a **C64 Screen** page (the text screen of the C64 or the Ultimate menu, as a snapshot or live, one picture a second, with PNG download) and a **Data Streams** page (start and stop the video, audio and debug streams, and open them in a player). See [Web page](#web-page).
- **Data streams to a plain IP address** work, and a stream to a host that was briefly unreachable recovers.
- **"PRKL ADDITIONS"** page in the main menu, and hotkey labels in the banner. The labels can be switched off: User Interface, "Prkl Banner Hotkeys".
- A build switch for the product names. See [Branding](#branding).
- **Interface Style**: the menus as the official firmware has them, or as Gideon's own firmware has them. See [Interface Style](#interface-style).
- **Memory reads that keep off a working disk drive.** Reading the C64's memory over the network could silently damage a LOAD or SAVE. In this version a read no longer stops the C64 (Gideon's code), and prkl's `drive_idle=1` is kept. See [Memory reads and the disk drives](#memory-reads-and-the-disk-drives).
- **Disk Image Default** (User Interface): which entry comes first in the menu of a D64, D71, D81 or G64 image. "Smart" is what the official firmware does: "Run Disk" first for the first image you open in a folder, "Mount Disk" first for the next ones in the same folder. "Run Disk" and "Mount Disk" put that entry first every time. It takes effect at once.

### New in the 1.2.1 line

- The base is official 1.2.1, so everything Commodore and Gideon added between 1.1.0 and 1.2.1 is there.
- The FlashPatch reads the FPGA type before it writes and picks the address that belongs to it. On an FPGA it does not know it writes nothing.
- Every patch is built in two forms, `.ue2` and `.cfw`. See [Files](#files).
- The FlashPatch can install prkl's Web Remote Control page. It asks first. See [Web page](#web-page).
- The search list is written anew on the 1.2.1 search code and keeps its connection fixes. A server can be given by IP address. Each service keeps its own search form.
- Fixed: the "WASD Port 1/2" modes of the Joystick Swapper never switched on. C=+J now keeps the WASD mode.
- Fixed: an oversized `branding.json` could write outside its tables.
- Fixed: C=+L in the main menu wrote through a null pointer.
- Fixed: the C64 Screen page drew the BASIC start screen with the menu font. It now also shows the border and background colours.
- Fixed: `branding.json` was read again for every telnet connection, which leaked a little memory each time. It is read once.
- Fixed: the heap figures in System Information and in the developer heap line showed zero.
- Fixed: a search on a home server that answers with many matches at once failed.
- `/v1/info` reports the product as "C64 Ultimate" whatever the branding, because tools on the network look for that name.

### Dropped, and why

- **prkl's own USB mouse code** (auto scaling, divisor, sensitivity): gone since `1.1.0s2p7`. The official firmware now has Gideon's USB HID support with its own mouse settings under "Joystick & Controllers".
- **All the backports from Gideon's repository** that the 1.1.0 line carried (hex viewer, PDsid and SIDkick-pico detection, FTP and telnet fixes, and so on): they are part of 1.2.1 itself.
- **Spiffy's time zone corrections**: 1.2.1 has a newer time zone table. Replacing its rows would change what a stored setting means.
- **Spiffy's restyled full updater**: prkl does not ship a full updater. See [Files](#files).
- **Three of Spiffy's leak fixes**: 1.2.1 frees those lists itself.

### Differences from official 1.2.1 you may notice

- **Power Off is C=+K**, not C=+O as in Spiffy's firmware and prkl 1.1.0. C=+O opens the machine code monitor, as in the official firmware. There it works in the file browser only; in prkl it works in the main menu too.
- Some things Gideon's code has and the official 1.2.1 build leaves out are switched on: the network interfaces are listed in the file browser (as in prkl 1.1.0), the Wi-Fi access point list scans again when it is empty, Wi-Fi comes up at start when the module is already connected, and the modem offers the "Turbo232" hardware mode.
- The search opens with a box to pick the service, because there are two by default.
- **A search lists up to 100 results**, as in Spiffy's firmware. The official firmware asks for the first 20. If an answer is larger than the firmware can hold, it says so instead of showing part of it.
- **Search results show the characters a service escapes.** A title sent as `Castles \u0026 Dungeons` is listed as "Castles & Dungeons", and `\"`, `\\` and `\/` become the quote, the backslash and the slash. The official firmware lists the escape as it was sent. An escape for a control character (`\n`, `\t`, `\u000a`) stays as text, so that no line break gets into a title or a file name. This is for search answers only. The REST API follows Gideon's 3.16: it takes correct JSON only, so a comma after the last entry gives 400, and `GET /v1/version` says 1.0.
- **The settings "Enter Home on Startup" and "Home Directory"** are in the User Interface Settings. The official build leaves both out.
- **With "Enter Home on Startup" enabled, the file browser starts in the home directory**, at power-on and in a telnet session. The official build does neither. (Read from the official source; not compared on a machine.)
- **"New Search" is in the task menu.** The official build leaves it out.
- **"SID Detected Socket 1" and "SID Detected Socket 2" cannot be set over REST or from a `.cfg` file.** The supply voltage of a SID socket follows them, so only the detection at start sets them. REST answers 400 unless the value is the one the item already has; a line for them in a `.cfg` is skipped and the rest of the file is loaded. The official firmware accepts both. The refusal of a different value was tested on a PC and in an emulator only, not on a machine: the test machine has SID chips fitted, and a wrong value there would put the wrong voltage on a chip.
- **"Save C64 Memory" saves the C64's RAM.** The file holds the 64 KB of RAM, also the RAM under the BASIC and KERNAL ROMs and under the I/O area, whether the menu is open on the C64 screen or used over the network. The official firmware reads through the bus instead: with the menu open on the C64 screen large parts of the file are `$FF` or `$00`, with the machine running the file holds the ROMs and the I/O registers, and after a pause over REST it holds an old screen. The fix is Christian Gleissner's, from Gideon's code (issue #978).
- **A text setting that is too long for its row is shown cut, with "..." at the end.** A long "Home Directory" is the usual case. The value itself is kept whole, and the editor shows all of it.
- **A line in a `.cfg` file that is longer than 319 characters is skipped.** "Load Settings" reports it as "Line N: Line too long.", reads the lines after it as usual and says the file had errors. A section whose `[name]` line is too long is skipped whole. The official firmware reads such a line without its end and takes the rest of it for a new line. The settings files the firmware writes itself have no line that long.
- **A Telnet program's own messages are not taken for keys.** Programs such as PuTTY send a few bytes when they connect. The official firmware takes them for key presses: files get marked and put on the clipboard. prkl up to `1.2.1s2p23`, and the pre-release `1.2.1s2p23n3`, could also reset the C64, because one of the bytes is C=+X. The fix is Jarkko Lehti's, from Gideon's code (#1221).
- **Enter in a Telnet session does not swap the joystick ports.** Many Telnet programs send Enter as two characters, and the second one was read as C=+J. In the official firmware this happens when Enter confirms a menu entry; in prkl up to `1.2.1s2p23` and in `1.2.1s2p23n3` it happened on most presses of Enter. The fix is Jarkko Lehti's (#1219).
- **"Paddle Override" works.** The setting is under F2, both in "Joystick" and in "SID Addressing". In the official firmware, in prkl up to `1.2.1s2p23` and in `1.2.1s2p23n3` it has no effect: the override is always on. With "Disabled", a program that reads the paddles gets the values from the SID chip in the socket. "Enabled", the default, works as before. The fix is Jarkko Lehti's (#1249).
- **A context menu that was open when the menu was closed is shown again.** With "Interface Type" set to "Freeze", the official firmware, prkl up to `1.2.1s2p23` and `1.2.1s2p23n3` bring the file browser back without it, but the keys still go to it, and RETURN runs an entry you cannot see. The fix is Jarkko Lehti's (#1248).
- **JiffyDOS LOADs from the SoftIEC drive wait longer for the C64.** At the start of each part of the file the drive holds its answer for 200 µs. In prkl up to `1.2.1s2p24` and in the source of the official firmware it is 50 µs; a C64 that looked too late took the file for finished and stopped the LOAD early, with no error from the drive. The fix is JC-000's, from Gideon's code (#1130).
- **JiffyDOS SAVEs to the SoftIEC drive stay whole while something reads the C64's memory.** After each byte the drive now holds its acknowledge for 40 µs. In the source of the official firmware, in Gideon's code, in stable prkl and in `1.2.1s2p25n1` it is 10 µs. JiffyDOS looks for it only once, about 2 µs before those 10 µs end. A read of the running C64's memory, also by the C64 Screen page, delays the C64 a little. The C64 then missed the acknowledge, and the file on the drive was cut short without an error. In our test beside such reads 0 of 50 SAVEs were right before and 50 of 50 are now. This was measured on a PAL machine only. Stable prkl `1.2.1s2p27` keeps the 10 µs; there a read waits for a gap between two bytes instead.
- **Uploads to the machine are faster over slow lines and lines that lose data.** The sender may now have 12 packets on the way instead of 5, and busy connections share the receive buffers. In our test on this line, over a connection with 100 ms delay and 8% of the packets lost, four uploads at once together ran at 129 to 155 KB/s instead of 57 to 74. The work is Don Namron's (DonNamron, #8). The cost: while four uploads to the SD card run, other network traffic is answered about half as fast (a short REST answer in 208 ms instead of 107, a ping in 98 ms instead of 48). No ping was lost. Not tried: Wi-Fi and USB network adapters.
- **JiffyDOS transfers on the SoftIEC drive wait while the C64 is stopped**, by a read with `mode=stop` or by a write to its memory. In our test beside 4 KB reads with `mode=stop`, 0 of 10 SAVEs and 0 of 10 LOADs were right before and 10 of 10 each are now. The fix is Don Namron's (#7). Without JiffyDOS such stops still do harm, see [Memory reads and the disk drives](#memory-reads-and-the-disk-drives).
- **Deleting a folder also deletes the hidden files in it**: names that start with a dot, and files with the FAT "hidden" mark. The question before it ("Are you sure?", or "Delete 2 files?") does not mention them. The official firmware and stable prkl up to `1.2.1s2p27` delete the files you see, keep the folder and say "ACCESS DENIED". A hidden file that is also read-only still stays, and the folder with it. The change is Jarkko Lehti's, from Gideon's code (#1290).
- **"Move to..." takes a folder's hidden files along to another drive.** The official firmware and stable prkl up to `1.2.1s2p27` move the other files, leave the hidden ones behind and say "ACCESS DENIED". Gideon's code with #1290 says "Move complete." and the hidden files are gone from both drives; prkl copies them first. A moved file loses its "hidden" mark. "Copy to..." still leaves hidden files out, without saying so.
- **Command interface, `$17` (go to the home directory) follows the setting.** C64 programs send it; the menus do not use it. The official firmware and stable prkl up to `1.2.1s2p27` answer "00,OK" and mostly stay where they were, because they only know the setting as it was at the start, and only with "Enter Home on Startup" on. Now the program goes to "Home Directory", and gets "83,NO SUCH DIRECTORY" if that folder is not there. **With the empty default it goes to the top level, `/`**, so a program that relied on staying where it was will notice. The fix is Jarkko Lehti's, first part by Barry Walker, from Gideon's code (#1291).
- **Command interface, `$15` (new): which folder was I started from?** A program started with "Run", "Load" or "Mount & Run" in the file browser goes to that folder and gets its path. The firmware stores the path only after the program has started, so a program that asks at once can get "88,NO INFORMATION AVAILABLE" (4 of 8 starts of a BASIC program in our test); asking again a moment later worked every time. After a start over REST the answer is always 88. The official firmware answers "99,FUNCTION NOT IMPLEMENTED". It is JC-000's, from Gideon's code (#1225).
- **The colour schemes have other names**, listed under [Branding](#branding). From `1.2.1s2p27` a `.cfg` file saved on the official firmware loads with its scheme. The other way, a `.cfg` saved on prkl gives one error line for "Color Scheme" on the official firmware, beside "ignored" lines for the settings only prkl has; the rest of the file is loaded, and you set the scheme there by hand. (Read from the official source; not tried on a machine.)
- **"Power LED" in the keyboard lighting settings** (machines with the light board only) keeps the power LED green or red whatever the keys do, also in "Off". The default, "Follow lighting", is the official behaviour: green in "Fixed Color", dark with the keys in "Off", part of the pattern in the other modes.
- **New setting "Lighting Effects"** (keyboard lighting settings, machines with the light board only), "Off" by default. With "Off" the lights are as without it, and this line is all that is new in the menu. "On" changes no light by itself; it adds two choices. "Mode" gets "Effects": pressed keys light up and send out waves, sparks or ink, SID music and the disk drive's head can be shown, and a show can run when no key is pressed for a while. "Power LED" gets "Custom": two outputs with a color each, for drive power, drive activity, USB activity and more. With "C64 Override" on, a C64 program can also set the power LED in "Programmatic"; the program has to open the LED registers itself. If you switch "Lighting Effects" off again, "Effects" counts as "Default" and "Custom" as "Follow lighting" until it is on. The effects are Don Namron's (DonNamron, #5). See [Lighting effects](#lighting-effects).
- **"WiFi Enabled" in the Wi-Fi settings is kept over a power cut.** "Enable" and "Disable" in the menu change this setting. The official firmware has no such setting there, and Wi-Fi is on again after a power cut. The Wi-Fi module of official 1.2.1 (firmware 1.14) can ignore an "Enable" when Wi-Fi was switched off while it searched for networks. prkl notices this and switches Wi-Fi off and on once more, so Wi-Fi may come on about 3 seconds after the "Enable". Module firmware 1.22 and later does not need this.
- **Reading the C64's memory over the network does not stop the C64.** `GET /v1/machine:readmem` reads byte by byte while the C64 runs, so large reads are slower. `mode=stop` asks for the old fast read. The code is JC-000's and Christian Gleissner's, from Gideon's firmware (#1252, #1254). See [Memory reads and the disk drives](#memory-reads-and-the-disk-drives).
- **New setting "Telnet Line Drawing"** (User Interface Settings): what a Telnet session sends for the lines of boxes. "VT100" is the default and is what the official firmware sends. If your Telnet program shows letters instead of lines, try "UTF-8", "ASCII" or "CP437 (Win telnet)". It is Jarkko Lehti's (#1240).
- **New setting "IDE64 Mode"** (SoftIEC Drive Settings), "Disabled" by default. With "Enabled" an IDE64 cartridge can use its own fast loader with the SoftIEC drive. For everybody, the SoftIEC drive now also answers the short signal an IDE64 sends; before, all drives on the bus could answer "DEVICE NOT PRESENT". Both are Jarkko Lehti's (#1228). They were not tried with a real IDE64 here; LOAD and SAVE with the normal KERNAL and with JiffyDOS were.
- **The machine code monitor shows the bank the running program uses.** On the test machine, prkl `1.2.1s2p24` and `1.2.1s2p23n3` always showed bank 7. To find the bank the monitor stops the C64 for a moment, changes a byte in memory and puts it back. Bank 0 is shown as 4, which maps the same memory. The fix is Christian Gleissner's (#1210).

---

## Files

| File | What it does |
|---|---|
| `Prkl_SoftPatch_<version>.ue2` / `.cfw` | Starts prkl from RAM. Nothing is written. A power cycle brings back what is in flash. |
| `Prkl_FlashPatch_<version>.ue2` / `.cfw` | Writes prkl into flash, in place of the firmware application. If you say yes to its second question it also replaces the Web Remote Control page (`/Flash/html/index.html`) and writes the two scripts its BASIC editor loads (`special.js`, `cbm_prg_studio.js`) beside it. The FPGA core, the Wi-Fi module firmware, the ROMs, your settings and the other files in `/Flash` are not touched. |
| `Prkl_<version>.txp` | The prkl firmware by itself, for a machine with [MultiCore](#multicore) installed. MultiCore starts it; it is not a file for "Run Update". |

`.ue2` and `.cfw` hold the same program. A `.cfw` has an extra header with the product name; machines that only accept `.cfw` need that form.

Both patches check the machine before they do anything and stop if it does not match:

- FPGA core version 126 (hex `26`), the one official 1.2.1 installs
- Wi-Fi module firmware 1.14, likewise
- a checksum over the firmware inside the patch

So the machine must already run **official 1.2.1**. Update it with the official updater first if it does not.

On a machine with [MultiCore](#multicore) installed both patches stop before these checks and do nothing.

What has been tested:

| Machine | SoftPatch | FlashPatch |
|---|---|---|
| Commodore 64 Ultimate, FPGA XC7A50T | `.ue2` and `.cfw` tested | `.ue2` tested, `.cfw` not run |
| Machines with the larger FPGA XC7A100T | **untested** | **untested** |

> **The XC7A100T machines are not tested.** Nobody on the project has one. The FlashPatch has the write address for that FPGA from the official updater's source, and that is all that can be said.
>
> The **SoftPatch is safe to try** on any machine: it runs from RAM, writes nothing, and a power cycle brings back what was there. Its checks stop it before it starts anything if the machine does not match. The FlashPatch on an untested machine is at your own risk.
>
> If you try either patch on such a machine, please report how it went in the [issues](https://github.com/jusii/prkl_ultimate/issues):
>
> - which machine
> - the FPGA type the loader shows (the "FPGA:" line)
> - the file you used, `.ue2` or `.cfw`
> - what the loader printed
> - whether the firmware started
>
> A report that it works is as useful as one that it does not.

prkl has no full updater for release. The build can make one (`INTERNAL_Prkl_FullUpdate_*`); it also rewrites the FPGA core, the Wi-Fi module and the ROMs, and it is a development tool only.

Release files are not kept in the repository. When a version is released they are on the [Releases page](https://github.com/jusii/prkl_ultimate/releases).

---

## Installing

**You do this at your own risk.** A firmware that does not start after a FlashPatch can leave you with a machine that needs a JTAG programmer to recover.

1. Make sure the machine runs official 1.2.1.
2. Copy `Prkl_SoftPatch_<version>.ue2` to the machine: a USB stick, the SD card, or FTP to `/Temp`.
3. Select the file in the file browser and choose "Run Update". The loader shows the checks and asks "Kickstart ...?". Answer Yes.
4. Try it. The title bar and System Information show the prkl version. If anything is wrong, switch the power off and on: the machine is back on what it had.
5. When you are satisfied, run `Prkl_FlashPatch_<version>.ue2` the same way. It says "Programming FLASH!" and asks two questions before it writes anything: "Program ...?" and "Update Web Remote Control page too?". Yes is preselected for both. Do not cut the power while it writes. It restarts by itself.

Start the patch from the machine's own screen or keyboard. The question has to be answered there.

A later prkl version is installed the same way, over the old one.

## Going back to the official firmware

Run the official updater for your firmware version (`update_1.2.1.ue2` or `.cfw`) with "Run Update", like any update. It rewrites the firmware application, so prkl is gone afterwards.

This was tested on the XC7A50T machine with the `.ue2` form: from prkl `1.2.1s2p12` in flash, `update_1.2.1.ue2` was accepted and the machine came back as official 1.2.1. The `.cfw` form was not run.

**Note your settings first.** The official updater asks "Reformat Flash Memory? (Recommended)". If you answer yes:

- every setting is back at its factory default, the video mode included
- the files in `/Flash` are gone: `server.json`, `branding.json`, prkl's web page and its two scripts `special.js` and `cbm_prg_studio.js`. The updater installs the official web page
- the network services (web, FTP, telnet) are off until you switch them on again in the menu

That is the state the machine was in after the test. What stays if you answer no was not tried.

Keep the official update file at hand before you flash prkl.

A SoftPatch needs no way back: power off, power on.

## MultiCore

[MultiCore](https://github.com/Jondalar/TRX64U-MultiCore) is a boot host for the C64 Ultimate: a boot menu that starts one of several FPGA cores. On a machine with MultiCore installed, prkl is started by MultiCore and not by the patches.

- **`Prkl_<version>.txp`** holds the prkl firmware and no FPGA core. The file of this line is named `prkl-next` inside, so MultiCore shows it as `prkl-next <version>` and keeps it apart from stable `prkl`. It names the cores it runs on, the two of official 1.2.1, by their SHA-256, and the Wi-Fi module firmware it expects, 1.14.
- **Register it once.** Select the file in MultiCore's file browser and press **P**. MultiCore copies it to its patches folder (`/SD/MultiCore/patches/` on MultiCore 0.4.0, `/SD/patches/` on older versions), so an SD card must be in the slot. From then on the Config menu of every boot menu entry whose core is the one of official 1.2.1 offers the patch: that entry starts with prkl or without. prkl then runs from RAM; the firmware in flash is not written.
- **The SoftPatch and the FlashPatch do nothing there.** Both show "MultiCore is installed. Start the patch from its Config menu (.txp)." and restart the machine, without announcing a start or a flash write. The FlashPatch would otherwise write over MultiCore's own program. The patches know MultiCore by a record it keeps in flash and by the checksum of its program, which that record names. Once the official updater has put the official firmware back, the checksum no longer matches and both patches work as usual.

The `.txp` is built to MultiCore's specification for it (T271). prkl was tested with Wi-Fi module firmware 1.14, the one official 1.2.1 installs.

### Starting prkl from MultiCore

1. Have the official firmware as a boot menu entry: in MultiCore press F3 (File Browser), select the official `update_1.2.1.ue2` and press **A**.
2. Download `Prkl_<version>.txp` from the [Releases page](https://github.com/jusii/prkl_ultimate/releases).
3. Put an SD card in the slot. In the File Browser select the `.txp` and press **P**. MultiCore copies it to its patches folder and names the entries that offer it.
4. In the boot menu (F1), go to the row of the 1.2.1 entry and press RIGHT. The menu has three rows on MultiCore 0.3.3: "Start with its settings", `prkl <version> [Patch]` and "Start with default settings". MultiCore 0.4.0 adds a fourth, "Take over settings from ...". Pick `prkl <version>` and press RETURN to start it once, or press **A** to make it the entry's auto config. With the auto config set, RETURN on the row of the entry starts prkl too, and so does switching the power on when the 1.2.1 entry is the auto entry (set with **A** in MultiCore's Edit menu, which is on F5 in 0.3.3 and on F7 in 0.3.6) and MultiCore's boot behaviour is "Auto". Without an auto config, RETURN on the row starts the plain firmware. MultiCore 0.3.0 was different: it started the auto entry after a countdown, and RETURN on the row always started the plain firmware.
5. For a new prkl version, do the same with the new file.
6. To remove prkl, delete the file from the patches folder (File Browser, DEL twice): `/SD/MultiCore/patches/` on MultiCore 0.4.0, `/SD/patches/` on older versions. If it is in both, delete both.

Steps 1, 3, 4 and 6 were walked on MultiCore 0.3.3 with prkl 1.2.1s2p22. In step 4 that was a start by RETURN in the Config menu, a start by RETURN on the row with the patch as auto config, and a start at power-on.

On MultiCore 0.3.6 with prkl 1.2.1s2p23, steps 1 and 3 and the start by RETURN in the Config menu were walked. The auto config, the start at power-on and step 6 were not walked on 0.3.6. On MultiCore 0.3.10 with prkl 1.2.1s2p24 the same steps were walked; it asks "Start full firmware?" after RETURN, and a second RETURN starts prkl. On MultiCore 0.4.0 they were walked with stable prkl 1.2.1s2p26 and 1.2.1s2p27. Of this line, `1.2.1s2p25n1` was walked the same way on 0.3.10 and on the pre-release 0.4.0-rc1.

MultiCore 0.3.3 keeps settings for each firmware it starts. After prkl had run from the `.txp`, MultiCore wrote `update_1.2.1.ue2.settings.bin` beside the official update file on the SD card when it started the next time. prkl's settings were the same before and after.

The `.txp` brings no web page. The machine keeps serving the page that is in its flash, and only the FlashPatch writes prkl's page there. An older prkl page (before `1.2.1s2p21`) left in flash reads the screen four times a second and does not ask for idle drives. With the normal KERNAL that was not tried. With JiffyDOS it damages LOADs from drive A, see [Memory reads and the disk drives](#memory-reads-and-the-disk-drives).

### Do not run the FlashPatch on a MultiCore machine

The patches were run on machines with MultiCore 0.3.0 RC2, 0.3.0, 0.3.3, 0.3.6, 0.3.10, 0.4.0-rc1 and 0.4.0, and both stopped as described.

- **MultiCore 0.3.0** writes its recovery program and its record in flash when it is installed, and so does RC3 by its release notes. A fresh installation is protected from the first start.
- **MultiCore 0.2.1 and 0.3.0 RC2** write the record only some time after their own program has first run. Until then the patches do not see MultiCore and do not stop.

So the warning stays for every MultiCore machine: do not run the FlashPatch there, whether it stops you or not. It would write over MultiCore's program.

---

## Web page

The Web Remote Control page is what you see when you open the machine's address in a browser (the "Web Remote Control Service" has to be enabled). It is a file in the machine's flash, `/Flash/html/index.html`, separate from the firmware. Two scripts beside it, `special.js` and `cbm_prg_studio.js`, are loaded by its BASIC editor.

The FlashPatch asks "Update Web Remote Control page too?" before it writes anything:

- **Yes** (preselected): after the firmware it writes the two scripts and then replaces the page with prkl's, which has the C64 Screen and Data Streams pages.
- **No**: the file stays as it is. Choose this if you have edited the page yourself, or want to keep the official one.

If the page cannot be written the loader says so and carries on; the firmware is already installed at that point. The SoftPatch never writes the page, so a SoftPatch start shows whatever page is in flash.

To install the page by hand, with FTP enabled on the machine:

    ./upload-html.sh <address of the machine>

or copy `html/special.js`, `html/cbm_prg_studio.js` and `html/index.html` to `/Flash/html/` yourself. The official updater installs the official page again. It leaves the two scripts in place, unused by the official page, unless you answer Yes to its "Reformat Flash Memory?": that empties the flash disk.

Notes:

- The C64 Screen page shows text screens only. Bitmap graphics, sprites and custom character sets are not drawn. While the Ultimate menu is open the page shows the menu, read from the menu itself (`GET /v1/machine:menu_screen`); that read does not stop the C64. The menu is drawn on the C64's default blue, not its own background.
- Reading the screen does not stop the C64. The bytes of one picture are not all from the same moment, so a screen that changes quickly can look mixed.
- On "Play" the page reads once a second, and not at all while its tab is hidden. While a disk drive works it holds the picture. See [Memory reads and the disk drives](#memory-reads-and-the-disk-drives).
- The video stream has its own packet format. A normal player cannot show it. [vlc-u64stream](https://github.com/jusii/vlc-u64stream) is a VLC plugin for it; the "Open in Player" buttons hand VLC a playlist.
- The page loads its script libraries from the internet (jsDelivr), as the official page does.

---

## Memory reads and the disk drives

Reading the C64's memory over the network (`GET /v1/machine:readmem`) no longer stops the C64. The C64 Screen view of the web page reads this way, and so do other tools that show or watch the C64's memory.

**What was wrong.** In the official firmware and in prkl up to `1.2.1s2p20`, a read stopped the C64 while the bytes were copied. During a LOAD or SAVE on an emulated disk drive that could damage the transfer. Mostly there was no error: the file on the disk was too short, or the program in memory was, behind a normal "READY.". With one C64 Screen view on "Play", 25 of 36 test transfers were damaged, all of them silently. prkl `1.2.1s2p21` to `1.2.1s2p24` and `1.2.1s2p23n3` read in pieces of 16 bytes, which made it rare: 3 of 86.

**How it works in this version:**

- **A running C64 is read byte by byte, without being stopped.** This is Gideon's code (#1252, #1254). It replaces prkl's 16-byte pieces. In 134 test transfers beside a tool that read without asking for idle drives, none was faulty; 20 of them were beside reads sent back to back, which made every SAVE fail before.
- **Large reads are slower**: 1000 bytes take about 45 ms, 8 KB about 0.3 s and all 64 KB about 2.3 s. With `mode=stop` that is 13 ms, 32 ms and 0.2 s. The web server answers nobody else during a read.
- **`mode=stop`** stops the C64 for one fast copy, as the official firmware always does. It can damage a transfer that is running. `mode=live` is the default.
- **`drive_idle=1`**, prkl's own parameter, is kept: `GET /v1/machine:readmem?address=0400&length=1000&drive_idle=1`. The memory is then read only while no emulated drive has its motor on. If a motor is still on after 0.2 seconds, nothing is read and the answer is HTTP 423 with the error text "Drive busy". It can be combined with `mode=stop`, and there it is needed most. Official firmware does not know the parameter and answers HTTP 400, so a tool that also talks to official firmware must then ask again without it.
- A paused C64 is read in one piece, as before.
- **The C64 Screen view** reads once a second, not at all while its tab is hidden, and holds its picture while a drive works. It shows "Drive busy, picture held" and carries on by itself when the drive's motor stops. The motor runs on after a transfer, so the picture stays held a little longer: 3 to 4 seconds on a 1541, up to 11 seconds on a 1581, and about 22 seconds on a 1571, because that drive keeps its motor running that long.

**What is left:**

- The bytes of one read of a running C64 are not all from the same moment. Pause the machine first, or use `mode=stop`, if they have to fit together.
- **Writing memory** (`writemem`) stops the C64 for the whole copy, as before.
- **Printing and SoftIEC on a PAL C64.** Up to `1.2.1s2p24` a read could stop the C64 for good while it printed to the virtual printer or wrote to the SoftIEC drive. This is fixed here for the normal read (#1276, Jarkko Lehti). Real drives on the serial bus were not tested beside a reader.
- **Do not use `mode=stop` or write large blocks while something prints or writes to the SoftIEC drive.** Both stop the C64, and it can then still wait for good. prkl holds the signal in question for 250 µs (Gideon's code: 80), which helps with stops of up to about 128 bytes: with 64 and 128 bytes 2 of 40 test runs hung instead of 26 of 40. It does not help with 256 bytes and more: beside 4 KB reads with `mode=stop` every run hung. Small writes are not safe either, only less likely to do it. From 128 bytes on, single lines were also lost or damaged where nothing hung.
- **C64 programs that use the command interface (UCI).** A reply arrives whole: while one is waiting, a read stops the C64 for a moment, as `mode=stop` does (#1258, JC-000). Bytes the program *sends* can still arrive twice while something reads the memory, also the Screen page. That needs a newer FPGA core. Read with `mode=stop` while such a program runs, or close the page.
- **Such programs run slower while a tool reads memory without a pause.** In our test beside constant 4 KB reads they ran at 38% of their normal speed (627 commands a second instead of 1,665). Stable prkl `1.2.1s2p27` reads in another way and keeps 80%.
- **With JiffyDOS, a LOAD from drive A is damaged by reads without `drive_idle=1`**, although a read no longer stops the C64. Beside a reader that fetched the screen three times a second, 4 of 4 LOADs had wrong bytes (71 to 94 in the three counted), with a normal READY and no error. `drive_idle=1` was tested with JiffyDOS on `1.2.1s2p25` only, where 0 of 148 transfers were wrong.
- **`drive_idle=1`** only looks at the motors of the two emulated drives. It does not cover the SoftIEC drive, the printer or the command interface.
- **The web page is part of the FlashPatch only.** With the SoftPatch or the `.txp` you keep the page that is in the machine's flash. To get the new page, say yes to the FlashPatch's question or install the page by hand, see [Web page](#web-page).

All of this was measured on one machine, the Commodore 64 Ultimate with the XC7A50T FPGA.

---

## Lighting effects

Only on machines with the light board. Everything here is by Don Namron ([c64u-led-patch](https://github.com/DonNamron/c64u-led-patch)), made for the official firmware and brought to prkl by them in #5. prkl added the switch, and its own "Green" and "Red" for the power LED stay.

- **What stays the same with "Off":** the lights in every mode, the old settings and what they hold, and the speed of everything else. The firmware file is 42 KB larger and uses 25 KB more memory, and over the REST API the store "Keyboard Lighting" has 22 more settings, also with "Off". If you use a settings file (`.cfg`) or the REST API, "Effects" and "Custom" can be set while the switch is "Off"; they count once it is "On".
- **What it costs with "On":** the effects are drawn 50 times a second, before all other work. Measured on one machine over the wired network, against the switch "Off" in the same build:

  | | Off | "On", old mode | Splash | Heaviest set, with constant typing |
  |---|---|---|---|---|
  | Short REST answer | 10.9 ms | 10.9 ms | 12.4 ms | 16.4 ms |
  | FTP upload / download, KB/s | 999 / 1,135 | 990 / 1,135 | 915 / 1,044 | 755 / 853 |
  | Command interface, commands a second | 1,686 | | 1,537 | 1,236 |

  "Splash" costs its 8% also when no key is pressed. The heaviest set (Phosphor with radius 17, 8 seconds and SID notes) takes about a quarter of the network speed, and is drawn 40 times a second. A custom power LED costs about 1%. LOAD and SAVE on drive A and on the SoftIEC drive took the same time in all of them, and programs on the C64 ran at the same speed.
- **"SID Notes" follows an UltiSID, not a real SID chip.** With real SIDs in the sockets, map "UltiSID 1 Address" to the same address (normally `$D400`) and leave "Vol UltiSid 1" off in the audio mixer: the sound comes from the real chips and the lights from the silent UltiSID. The SID player unmaps it again when it picks a real chip for a tune; set "SID Player Autoconfig" to "Disabled" to keep the lights there. Seen on one machine with a 6581 and an 8580.
- **Going back to an older prkl:** a stored "Effects" is shown as "Default" and a stored "Custom" as "Follow lighting" there. The official firmware shows "Default" too; it has no setting for the power LED. If you save the keyboard lighting settings with the older version, the switch and everything chosen for the effects are at their defaults when you come back.

---

## Search services

The file search ("Internet File Search" in the main menu, F6 in the file browser) asks which service to use. Without a configuration file there are two:

| Name | Server | Client id |
|---|---|---|
| Assembly 64 | `hackerswithstyle.se` | `Spiffy` |
| Commercial Server | `commoserve.files.commodore.net` | `Commodore` |

"Commercial Server" is the service the official firmware uses. Both servers only answer client ids they know.

To set your own list, put a file at

    /Flash/config/server.json

for example:

```
{
    "assembly64": [
        { "name": "Assembly 64",       "host": "hackerswithstyle.se",            "client-id": "Spiffy" },
        { "name": "Commercial Server", "host": "commoserve.files.commodore.net", "client-id": "Commodore" },
        { "name": "My Home Server",    "host": "192.168.1.64", "port": 8000 }
    ]
}
```

The file replaces the built-in list. Fields of an entry:

| Field | Needed | Default |
|---|---|---|
| `name` | yes | |
| `host` | yes | A host name or an IP address |
| `port` | no | 80 |
| `client-id` | no | `Spiffy` |
| `url-search` | no | `/leet/search/aql/0/100?query=` (the first 100 results; `/leet/search/aql?query=` gives the server's own number, 20 on Assembly 64) |
| `url-patterns` | no | `/leet/search/aql/presets` |
| `url-entries` | no | `/leet/search/entries` |
| `url-download` | no | `/leet/search/bin` |

Rules:

- At most 8 entries are used, and the file may be at most 4096 bytes.
- An entry with a missing or empty name or host, a text longer than 96 characters, a path that does not start with `/`, or a port that is not a number from 1 to 65535 is skipped. The other entries still load.
- If the file cannot be read as JSON, or no entry is usable, the built-in list is used.
- The file is read once, the first time the search is opened. Restart the machine after changing it.
- It is not read in safe mode.
- An answer from a server may be at most 16 KB. A server that sends more matches than that at once fails with "Connection FAILED".

A sample is in [config/server.json](config/server.json).

For a server of your own, see [Spiffy's Home Assembly 64](https://github.com/spiffycrew/Spiffy_Home_Assembly_64). It lets the machine reach files on your own computer.

---

## Branding

The source tree holds two sets of product names, chosen when the firmware is built:

| | Default build | `BRANDING=1` |
|---|---|---|
| Title | SIXTY FOUR / ULTIMATE | COMMODORE 64 / ULTIMATE, with the logo |
| Product name (telnet, FTP, loader) | 64 Ultimate | C64 Ultimate |
| Default host name | 64-Ultimate | C64-Ultimate |
| Colour scheme names | Retro 64 Blue, Retro 1 to 3, Retro 128 Gray | Commodore Blue, Commodore 1 to 3, C128 Style |
| Search | Internet File Search, "Commercial Server" | CommoServe File Search, "CommoServe" |

The release files are the default build. Some names are the same in both: the "C64U" abbreviations in the settings, the board revision names, and the product name in `/v1/info` and in the header of update files ("C64 Ultimate"), which other software depends on.

Independent of the build, you can set your own title and colours with a file at

    /Flash/config/branding.json

A sample is in [config/branding.json](config/branding.json). It can hold:

- `logo.title`: up to 2 lines of title text
- `logo.color`: up to 2 colours for the two title stripes
- `color-schemes`: up to 6 schemes, each with `name`, `border`, `background`, `foreground`, `selected`, `selected_bg`, `selected_rev`

Colours are C64 colour numbers, 0 to 15. Entries beyond these counts are ignored. The file may be at most 4096 bytes. It is read when the firmware starts and is not read in safe mode. Delete the file to get the built-in look back.

Why it exists, in Spiffy's words: separate branding files are a common way to ship open-source builds while keeping protected trademarks out of the source tree and out of the binaries.

---

## Interface Style

The firmware holds two looks and picks one when it starts:

| | C64U | Ultimate |
|---|---|---|
| Start screen | the launcher menu | the file browser |
| Settings (F2) | Video, Audio, System, Peripheral, Network, with short page names | grouped as in Gideon's firmware, with the full page names |
| Function keys | F1 action menu, F3 / F5 page up / down, F7 help | F1 / F7 page up / down, F3 help, F5 action menu |
| Footers, help texts, window corners, some entry names | as in the official firmware | as in Gideon's firmware |
| Search page | with the licence notice | without it |
| SID and MUS player title | THE C-64 ULTIMATE ... PLAYER | THE ULTIMATE C-64 ... PLAYER |

The setting is **User Interface, "Interface Style"**: `Auto`, `Ultimate` or `C64U`. `Auto` follows the machine, which on a Commodore 64 Ultimate means `C64U`. A change takes effect at the next start, so save the settings and restart.

The style changes what is drawn and what the keys do, nothing else. The defaults of the settings, the built-in ROMs, the light drivers and the product name belong to the machine and stay as they are. Stored settings are not touched by a change of style.

There is one list of seven colour schemes in both styles. The first six are the ones the firmware always had; the seventh, "Standard Blue", is the blue of Gideon's firmware. "Ultimate Black" and the 128 scheme differ in one colour between the two firmwares, and that colour follows the style.

In the Ultimate style there is no launcher. The "PRKL ADDITIONS" and "LICENSE INFORMATION" pages are in the action menu (F5) under "Prkl", after the last entry of Gideon's firmware. There is no banner, so the "Prkl Banner Hotkeys" setting is not shown; the hotkeys work and are listed on the help screen (F3).

---

## Hotkeys

They work while the menu is open.

| Key | Action |
|---|---|
| C=+X | Reset the C64 |
| C=+Z | Reboot |
| C=+B | Power cycle |
| C=+K | Power off |
| C=+J | Swap joystick ports (a WASD mode stays selected) |
| C=+L | Show the log |
| HOME | Go to the home directory |
| C=+HOME | Set the current directory as home (a path of up to 79 characters) |

On a USB keyboard, Ctrl stands in for C=.

---

## Building

You need Docker. The build runs in Gideon's toolchain image `ghcr.io/gideonz/riscv`.

    ./build.sh kickstart      # SoftPatch
    ./build.sh kickburn       # FlashPatch
    ./build.sh spiffy         # both

The results are `Prkl_SoftPatch_<version>.ue2/.cfw`, `Prkl_FlashPatch_<version>.ue2/.cfw` and `Prkl_<version>.txp` in the repository root. The version comes from `software/application/versions.h`.

- `./build.sh spiffy BRANDING=1` builds with the Commodore names. Remove the `output` and `result` folders of the targets first: object files do not notice the switch.
- A patch must be rebuilt whenever the firmware changes. It carries a checksum of the firmware and refuses to start one that does not match.
- There is no build switch for the look any more. One firmware holds both interface styles and picks at start, see [Interface Style](#interface-style).

For everything else about the source tree see Gideon's [README](README.txt).

Spiffy's tips for development still hold: copy the SoftPatch to `/Temp` over FTP, and see [quickstart.sh](quickstart.sh) for a build-upload-run script. Two cautions for 1.2.1. With "Temp Subfolders" on, `/Temp` can hold a `cache` folder that sorts before your file, so a script that blindly picks the first entry starts the wrong thing. And never automate the start of a FlashPatch.

---

## License

This project is licensed under the **GNU General Public License v3.0 (GPLv3)**. See [LICENSE](LICENSE.txt).

Copyright © Gideon Zweijtzer, SpiffyCrew et al. See [AUTHORS](AUTHORS.txt).

Gideon is the main author of the original project. He is not involved in this patch.

The notes below are the Spiffy crew's, in their words. Their FAQ and closing remarks are in the [Spiffy_Ultimate Readme](https://github.com/spiffycrew/Spiffy_Ultimate).

## Notes on Licensing
On social media we've seen some project-related discussions about the license, potential relicensing, and whether installing modified firmware could or should be prevented.
We'd like to clarify a few points:

### It's GPL
* The original project has been released under the open-source license [GPLv3 by its original creator](LICENSE.txt) (at least since 2011).
* Over the years, [dozens](AUTHORS.txt) of people have contributed. _(The vast majority of the work, of course, was done by Gideon, who deserves almost all the praise for his excellent work and long-term commitment!)_
* The GPL does not distinguish between large and small contributions, nor does it depend on who owns or maintains a repository or who initiated a project.
Every developer owns the copyright for their contributions. Even if it's just a single line of code - you own the copyright for your work.
Relicensing a GPLed project thus requires the explicit permission of *every single* contributor.
Otherwise, the contributions of non-consenting contributors would need to be removed. Neither of these options is practical for an open-source project that has existed for many years - and accepted contributions.
* Even if a project fork was successfully relicensed as closed-source, that would cut it off from any further contributions from the original GPL-licensed project.
What you clearly cannot do, of course, is run an open-source GPL-licensed project as a front end - and then quietly move community contributions from the GPL project into a closed-source back end fork.
* The GPL requires any derivative work to be released under the same license. So, no matter how much a project fork is changed or how much bling is added, it remains under the GPL.

This entire discussion, however, is a storm in a teacup, since the fork in question is in fact published (see [3.14](https://github.com/GideonZ/1541ultimate/commits/v3.14) and [1.1.0](https://github.com/GideonZ/1541ultimate/commits/1.1.0)) including the GPLv3 license attribution - as it needed to.

* By the way, if you’re still unsure about the versions, you can compare the Git commit IDs of the referenced source trees with the "Git hash" shown under "System Information" (when running the official firmware 3.14 or 1.1.0) to confirm that they match the exact source trees used to build those firmware images.

* You can also check their Git history to verify that they are forks of the original open-source project and still include community contributions from many [AUTHORS](AUTHORS.txt).

So, it's GPLv3. Just glad we could clarify this. 😊

### GPLv3 & The Right to Tinker
The (original) project is licensed under GPLv3 - not GPLv2. That may seem like a minor detail. It is not. GPLv3 explicitly added the "_right to tinker_", which GPLv2 lacked.

You can check the details in the [LICENSE](LICENSE.txt), or, read the GNU project's [GPLv3 guide](https://www.gnu.org/licenses/quick-guide-gplv3):

> Some companies have created various different kinds of devices that run GPLed software, and then rigged the hardware so that they can change the software that's running, but you cannot.
> 
> Protecting Your Right to Tinker
> 
> Tivoization is a dangerous attempt to curtail users' freedom: the right to modify your software will become meaningless if none of your computers let you do it.
> GPLv3 stops tivoization by requiring the distributor to provide you with whatever information or data is necessary to install modified software on the device.
> This may be as simple as a set of instructions, or it may include special data such as cryptographic keys or information about how to bypass an integrity check in the hardware.
> It will depend on how the hardware was designed - but no matter what information you need, you must be able to get it.

So, tinkering with a hardware device shipped with firmware based on a GPLv3 sources is legal - and is, in fact, one of the key rights GPLv3 was designed to protect.
That is good news. If you bought a device running GPLv3-based firmware, you can request the vendor to release the source code and allow you to build and install modified firmware (which has worked just fine for us, so we’re good... so far! 😄).
And you have this right - even if a vendor failed to notify you about your rights, as required by the GPL (license information must be embedded in or provided with every shipped unit and software/firmware release).

Again, glad we could clarify this.

### However...
You have the right to tinker, but you also take responsiblity once you modify a device's firmware.
If you break or brick something, don't blame the hardware vendor - nor us, nor anyone else...

## Trademarks

The source tree of the product firmware contained trademarks and logos. Spiffy removed them from the texts the default build shows, except where naming a thing is fair use (a printer model, for example). In prkl 1.2.1 the same texts sit behind the `BRANDING` build switch, which is off by default. "Commodore" and the Commodore logo are trademarks of their owner. This project is not affiliated with or endorsed by them.

## AI tools

AI tools are actively used in this project: for writing and reviewing code, for running and measuring tests, and for this text and the release notes. Every release is run on a real Commodore 64 Ultimate before it goes out, and a person decides what is merged and released.

## Credits

- **Gideon Zweijtzer** wrote the Ultimate firmware and has maintained it for many years. Nearly all of what runs on your machine is his work.
- **The Spiffy crew** (Nifty!, Snazzy) made the patch loaders, the hotkeys, the search list, the branding file and much more. prkl exists because their fork did.
- **Everyone in [AUTHORS](AUTHORS.txt)** who contributed to the original project, and the authors of the fixes that reached prkl 1.1.0 as backports and are now part of the base: Christian Gleissner, Bart van Leeuwen, WilfredC64.
- **Jarkko Lehti** wrote the fixes for Telnet, "Paddle Override" and the context menu in `1.2.1s2p24`, all taken from Gideon's repository, and found the cause of the hang on the serial bus that `1.2.1s2p25` fixes.
- **JC-000** wrote the JiffyDOS fix for the SoftIEC drive in `1.2.1s2p25`, also taken from Gideon's repository.
- **JC-000, Christian Gleissner, Jarkko Lehti, Enver Haase-Beer** and the others in the history wrote what this branch takes from Gideon's repository after the code of official 1.2.1.
- **Don Namron** (DonNamron) wrote the light effects and the custom power LED, and their test (#5). The fix for JiffyDOS beside a stopped C64 (#7) and the faster uploads (#8) are theirs too, and so is the fix for the command interface in stable `1.2.1s2p27` (#6). That one belongs to stable's way of reading memory and is not in this branch.
- **The Assembly64 team** runs the Assembly 64 server. They are not involved with this project. If you find the service useful, support the people who pay for its storage and bandwidth: [assembly64.hackerswithstyle.se](https://assembly64.hackerswithstyle.se).

Stay spiffy!
