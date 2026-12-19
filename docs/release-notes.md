QtFugue is TinyFugue 5.0 beta 8's engine in a desktop window, with the same
worlds, triggers, macros and `.tfrc`.

**New in 0.5.1:**

- **World › Add World...** and **World › Delete World**.
- A new secure world's certificate is checked when you add it. If the server
  made it itself, QtFugue shows it and asks whether to trust it. From then on it
  connects only if the server shows that same certificate.
- An example [.tfrc](https://github.com/aaronw2/qtfugue/blob/main/docs/example.tfrc).
- Packages for Linux, with a menu entry and an icon.

**Windows (64-bit):** download the `windows-x64.zip` file below, unzip all of
it into a folder, and start `qtfugue.exe` there. Nothing needs installing. The
program isn't signed, so Windows may warn about it the first time: choose
*More info*, then *Run anyway*. Spell checking needs a dictionary; the README
says where to get one. The password manager isn't in this build.

**Linux (64-bit):** there are packages for Ubuntu 24.04 and 26.04, openSUSE
Tumbleweed, Fedora and Arch Linux below. Unpack your distribution's file and
install what is in it; the
[README](https://github.com/aaronw2/qtfugue#linux-packages) has the command.
On others, build it from the source code with `./build.sh`. The same source
builds `tf`, the terminal program, with `./build.sh --text`.

**macOS:** it should build from source, but hasn't been tried yet.

How to use it: [docs/help.md](https://github.com/aaronw2/qtfugue/blob/main/docs/help.md).
