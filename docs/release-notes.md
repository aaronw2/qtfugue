QtFugue is TinyFugue 5.0 beta 8's engine in a desktop window, with the same
worlds, triggers, macros and `.tfrc`.

**To download it, click the word Assets below, at the end of these notes:** that
opens the list of files. The notes say which one you need.

**New in 0.6.2:**

- You can run QtFugue twice at the same time: worlds, highlights, buttons,
  macros and options you save in one are soon used in the other. If both change
  the same list, QtFugue asks before replacing it. Open each world in only one
  of them.
- A new sound, `psst.ogg`, for whispers: choose it for a rule in **Options ›
  Highlights...**. The help has the pattern to use.

**New in 0.6.1:**

- openSUSE Tumbleweed: the package of `tf`, the terminal program, uses OpenSSL,
  which you already have. It needed LibreSSL, so `rpm` refused to install it.

**New in 0.6.0:**

- QtFugue tells you about new releases: once a day it looks on GitHub, shows
  what's new and offers to download and install it. **Help › Check Every Day**
  turns that off, and **Help › Check for New Release...** looks at once.
- **Help › Report a Bug...** and **Request a Feature...** open a form on GitHub.
- Command buttons and macros can be for one world: they then show only in its
  tab, and different worlds can use the same key. Yours stay for all worlds until
  you choose a **World** for them.

**New in 0.5.8:**

- **Mail**, a box to tick beside **Page**'s **To** box, leaves what you type as
  mail (`page #mail`) for someone who isn't connected.
- The **To** box says that it takes several names, with spaces between them.

**New in 0.5.7:**

- **OOC**, after Shout above the input box (Ctrl+7), sends what you type with a
  `;` in front. **Options › Input Formats...** changes that. If a button or macro
  of yours has the key Ctrl+7, give it another.
- Mac: the Dock icon shows a badge when text arrives, instead of bouncing until
  you look. **Options › Dock Icon When Text Arrives** can make it bounce.

**New in 0.5.6:**

- Click in the output and start typing: the letters now go to the input box.

**New in 0.5.5:**

- Windows and Mac: **Options › Dictionary › Download Dictionary...** gets a
  spelling dictionary, for any of 99 languages and regional versions.
- Spell checking works with dictionaries in older encodings, such as the Polish,
  Greek and Slovenian ones. It marked correct words with accents as misspelled.

**New in 0.5.4:**

- Debian support: packages for Debian 12 and 13.
- Packages for the 64-bit Raspberry Pi OS, and Debian on other 64-bit ARM
  computers.
- The `.deb` and `.rpm` packages can be downloaded one by one, too.

**New in 0.5.2:**

- A setup program for Windows, which installs QtFugue for you alone or for
  everyone, and upgrades it.
- `install.sh` for Linux and macOS: builds QtFugue from its source and installs,
  upgrades or removes it, for you alone or for everyone.

**New in 0.5.1:**

- **World › Add World...** and **World › Delete World**.
- A new secure world's certificate is checked when you add it. If the server
  made it itself, QtFugue shows it and asks whether to trust it. From then on it
  connects only if the server shows that same certificate.
- An example [.tfrc](https://github.com/aaronw2/qtfugue/blob/main/docs/example.tfrc).
- Packages for Linux, with a menu entry and an icon.
- A version for the Mac, with the Mac's usual keys.
- One enormous line from a server can no longer hang the program.

**Windows (64-bit):** download and start the `windows-x64-setup.exe` file below;
it installs QtFugue for you alone or for everyone. Or unzip all of the
`windows-x64.zip` file into a folder, and start `qtfugue.exe` there. The
program isn't signed, so Windows may warn about it the first time: choose
*More info*, then *Run anyway*. Spell checking needs a dictionary:
**Options › Dictionary › Download Dictionary...** gets one. The password manager isn't in this build.

**Linux (64-bit):** there are packages for Debian 12 and 13, Ubuntu 24.04
and 26.04, openSUSE Tumbleweed, Fedora and Arch Linux below. Download the `.deb`
or `.rpm` files that end in your distribution's name, or its `.tar.gz` file,
which has all of them, and install them; the
[README](https://github.com/aaronw2/qtfugue#linux-packages) has the command.
On others, `./install.sh` builds and installs it from the source code, for you
alone or for everyone (`--system`), and `tf`, the terminal program, with `--both`.

**Raspberry Pi (64-bit Raspberry Pi OS):** download the files that end in
`debian-13-arm64` for the version made from Debian 13 (trixie), or
`debian-12-arm64` for Debian 12 (bookworm), and install them as on Debian.
GitHub builds and tests them on ARM computers, but nobody has used them on a
Raspberry Pi yet: please report what doesn't work.

However you install or upgrade it, your settings stay as they are.

**Mac (macOS 12 or later):** download `macos-apple-silicon.dmg` for a Mac with an
M-series chip, or `macos-intel.dmg`, open it and drag QtFugue to Applications.
GitHub builds and tests it on Macs, but nobody has used it on one yet: please
report what doesn't work. It isn't signed by Apple, so the first time macOS
refuses to open it: choose **System Settings › Privacy & Security**, then **Open
Anyway**. Spell checking needs a dictionary: **Options › Dictionary › Download
Dictionary...** gets one. The password manager isn't in this
build.

How to use it: [docs/help.md](https://github.com/aaronw2/qtfugue/blob/main/docs/help.md).
