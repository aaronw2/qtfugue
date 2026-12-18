# QtFugue help

QtFugue is TinyFugue (tf) with a window around it. Everything tf does
still works the way it does in a terminal (worlds, triggers, macros,
`/commands`, your `.tfrc`). QtFugue adds tabs, menus, highlighting,
buttons, spell checking and saved output on top.

For tf's own commands, choose **Help › tf Help** or type `/help` in the
**tf** tab.

## Contents

- [Getting started](#getting-started)
- [Worlds](#worlds)
- [Tabs](#tabs)
- [Typing and sending](#typing-and-sending)
- [Sending as say, whisper, page, spoof or shout](#sending-as-say-whisper-page-spoof-or-shout)
- [Characters outside ASCII](#characters-outside-ascii)
- [The output](#the-output)
- [The status line](#the-status-line)
- [Highlights](#highlights)
- [Command buttons](#command-buttons)
- [Macros](#macros)
- [Spelling](#spelling)
- [Fonts](#fonts)
- [Hover text](#hover-text)
- [Keyboard shortcuts](#keyboard-shortcuts)
- [Starting QtFugue from a command line](#starting-qtfugue-from-a-command-line)
- [Where QtFugue keeps things](#where-qtfugue-keeps-things)

## Getting started

When it starts, QtFugue loads tf's macro library, then your `.tfrc`, if
you have one. It looks first for its own, `tfrc` in its configuration
folder (see [Where QtFugue keeps things](#where-qtfugue-keeps-things)).
Without one, it reads the one terminal tf reads: `~/.tfrc`, `~/tfrc`,
then `.tfrc` or `tfrc` in the current folder. On Windows, `~` is your
user folder, for example `C:\Users\you`. Like terminal tf, QtFugue
connects to the first world your `.tfrc` defines, unless you start it
with `--no-connect`.

The first time you save a world or highlight in a `~/.tfrc`, QtFugue
saves the changed file as its own `tfrc` and uses that from then on. Your
`~/.tfrc` stays as it was, for terminal tf. To share one file with
terminal tf instead, put `/load ~/.tfrc` in QtFugue's `tfrc` (the worlds
and highlights in it can then only be changed by hand).

### Editing the tfrc

**Options › Edit tfrc...** opens the `tfrc` QtFugue reads as text, with
tf's help beside it. The help follows the word at the cursor, such as
`/addworld`, `/def` or `hiliteattr`. Press F1 to show it at once, type a
topic in **Help on**, or click a linked word in the help. **Save** writes
the file, keeping a backup as `<file>.qtfugue-backup`. A `~/.tfrc` is
saved as QtFugue's own `tfrc`, as above. tf reads the file when QtFugue
starts, so changes take effect the next time it starts. If the file was
changed by something else while the editor was open, QtFugue refuses to
save over it.

To add a world, choose **Options › Worlds...** (see [Worlds](#worlds)).

To connect:

- **World › Connect** lists the worlds you have defined. Choose one to
  connect to it, or to go to its tab if it is already connected.
- **World › Connect to Address...** asks for a host and port, for example
  `example.org 4201`.
- Or type tf's commands as usual: `/addworld`, `/connect`, `/world`.

**World › Disconnect** disconnects the world in the current tab.
**World › Load tf File...** runs `/load` on a file you pick.

## Worlds

**Options › Worlds...** lists the worlds tf can connect to: the
`/addworld` lines in your `.tfrc`, marked **(.tfrc)**, and the worlds
QtFugue keeps itself. **Add** makes a new one; **Remove** deletes the one
selected. For each world:

- **Name**: what it is called in tabs and in World › Connect. No spaces.
- **Host** and **Port**: the server, for example `example.org` and
  `4201`. Leave both empty for a world with no connection.
- **Character** and **Password**: the login tf sends when it connects.
  Leave them empty to log in yourself, or to use the `default` world's.
- **Type**: how tf logs in, and which of its hooks apply. `tiny` (and
  `tiny.muck` and so on) sends `connect <character> <password>`; `lp`,
  `diku` and `telnet` send them on lines of their own. You can type a type
  of your own.
- **Secure connection (SSL/TLS)**: connect with SSL (tf's `-x`). The
  server must offer it on that port.
- **Verify the server's certificate**: connect only when the server's
  certificate is valid for its host. If it isn't, tf says why (for example,
  that it is self-signed or has expired) and doesn't connect. Without
  this, as in terminal tf, any certificate is accepted: many MUDs use one
  they made themselves, and then the connection is encrypted, but nothing
  confirms who is at the other end. New worlds have it ticked; worlds that
  were already defined don't.
- **Keep the character and password in the password manager** (when
  QtFugue was built with one, see the README): the login goes into your
  system's password manager (the Secret Service, such as GNOME Keyring or
  KWallet, on Linux; the Keychain on macOS; the Credential Manager on
  Windows) instead of being written with the world. QtFugue reads it when
  it starts; the password manager may ask you to unlock it then.
- **Save in .tfrc**: keep the world as an `/addworld` line in your `.tfrc`,
  which terminal tf reads too. Otherwise QtFugue keeps it in its own
  settings. A backup of the `.tfrc` is made first, as for highlights.

**OK** or **Apply** saves the worlds and brings the running tf in line:
World › Connect changes at once, and a changed login is used the next
time the world connects.

Worlds defined in other files your `.tfrc` loads, or typed with
`/addworld`, still work but aren't listed. Certificate checking and the
password manager are QtFugue's own: terminal tf knows nothing of them.

**Passwords** written with a world (in the `.tfrc` or QtFugue's settings)
are plain text, as they always are in a `.tfrc`; the password manager
keeps them encrypted. QtFugue never types a password into tf, so it is
never in tf's `/recall` history.

**From the command line**, tf's commands work as usual: `/addworld -x
mymud example.org 4202` defines a secure world, and `/connect -x
example.org 4202` connects securely without one. Certificates of worlds
not set to be verified in the Worlds dialog aren't checked. Once the
connection is secure, tf says which cipher it uses.

## Tabs

Each world gets a tab of its own. The **tf** tab, always first, holds tf's
own messages and is where commands for tf go. It can't be closed.

A world's tab title shows its state:

| Title     | Meaning                                  |
|-----------|------------------------------------------|
| `name …`  | connecting                               |
| `name`    | connected                                |
| `(name)`  | not connected                            |
| `name •`  | new text arrived since you last looked   |

Hover over a tab to see its state in words. When text arrives while
QtFugue is in the background, the window asks for attention (the taskbar
entry flashes, or the Dock icon bounces).

Closing a connected world's tab asks first, then disconnects it. The tabs
that were open when you quit come back the next time, with their output.

## Typing and sending

The box at the bottom of each tab is where you type. You can drag the bar
above it to make it taller or shorter.

- **Enter** sends what you typed.
- **Shift+Enter** starts a new line in the box. Each line is sent on its
  own, as if you had typed them one after another.
- A line starting with `/` is a tf command, as in terminal tf.

**Lines you sent** are kept per world, 500 of them, and are there again
the next time you start QtFugue:

- **Up** on the box's first line, or **Ctrl+P** anywhere, goes back
  through them. **Down** on the last line, or **Ctrl+N**, goes forward
  again, back to what you were typing.
- **Alt+P** and **Alt+N** go back and forward through only the lines that
  start with what you typed before the cursor (tf's Esc-p and Esc-n).

**Page Up** and **Page Down** in the box scroll the output above it.

Terminal tf's screen settings (`visual`, `isize`, `scroll`, `keypad`,
`expnonvis`) are still accepted, so your `.tfrc` loads unchanged, but they
change nothing here: the window lays itself out. `/bind` and `/dokey`
still work from macros; the keys you press in the box are QtFugue's,
listed under [Keyboard shortcuts](#keyboard-shortcuts). `/suspend` isn't
available.

## Characters outside ASCII

**Options › Send Text as UTF-8** decides how letters outside plain ASCII
(é, Ç, ’, 日) are sent to servers. It covers what you type, commands,
buttons, macros, and the characters and passwords QtFugue keeps.

- **Off (the default):** text goes as Latin-1, which Fuzzball MUCK and
  other older servers accept. Fuzzball drops some bytes of UTF-8
  characters, so capital accented letters, curly quotes and dashes sent
  as UTF-8 come out garbled for everyone. With this off, curly quotes
  become `'` and `"`, dashes `-`, and "…" `...`; any other character
  outside Latin-1 (Greek, Cyrillic, CJK, emoji) is sent as `?`.
- **On:** text goes as UTF-8, for servers that handle it.

Text from servers is shown either way: as UTF-8 when it is valid UTF-8,
and as Latin-1 otherwise.

Matching such letters in text from the server:

- **Highlights** match the text as it is shown, so either form.
- **Regexp triggers** (`/def -mregexp`) also read both their pattern and
  the text as UTF-8 when it is valid UTF-8 and as Latin-1 otherwise, so a
  `.tfrc` saved as UTF-8 still matches a server that sends Latin-1.
- **Glob and simple triggers** compare bytes: one written in UTF-8 won't
  match the same word sent as Latin-1. Use a regexp trigger for those, or
  a `?` in place of the letter.

## Sending as say, whisper, page, spoof or shout

The buttons above the input (world tabs only) choose what
happens to a line before the world gets it:

| Mode    | Shortcut | The world receives (by default)     |
|---------|----------|-------------------------------------|
| Command | Ctrl+1   | the line as you typed it            |
| Say     | Ctrl+2   | `"` followed by the line            |
| Whisper | Ctrl+3   | `whisper {to}={text}`               |
| Page    | Ctrl+4   | `page {to}={text}`                  |
| Spoof   | Ctrl+5   | `spoof {text}`                      |
| Shout   | Ctrl+6   | `@shout {text}`                     |

For Whisper and Page, a **To** box appears: type the name there. It
remembers the last 20 names, most recent first. A line starting with `/`
is still a tf command in every mode.

Shout goes to everyone connected who listens to shouts. `@shout` is the
command in Fuzzball's starter database; a server may name it differently,
not have it, charge for it, or limit how often you can use it.

**Options › Input Formats...** changes what each mode sends, to fit your
server. `{text}` is what you typed and `{to}` the name in the To box. The
defaults suit TinyMUCK and Fuzzball servers.

The counter at the right, for example `112 / 1024`, is the length in bytes
of the longest line the world will receive, and the server's limit. Set
the limit in Input Formats. When a line reaches it, the counter and the
text turn red.

## The output

- **Colours and styles** from the server are shown as xterm shows them:
  16, 256 and 24-bit colours, bold, dim, italic, underline, strikethrough
  and reverse. Other codes, such as cursor movement and window titles, are
  removed. QtFugue tells servers that ask what it can show, so many send
  their full colours. In tf's attributes, `C#rrggbb` names any colour,
  for example `/echo -aC#ff8000 orange`, and `i` and `s` are italic and
  strikethrough.
- **Web addresses** (`http://`, `https://`, `www.`) are underlined. Click
  one to open it in your browser. Dragging across a link selects text
  instead. Right-click a link for **Open Link** and **Copy Link Address**.
- **Edit › Find...** (Ctrl+F) opens a search bar under the output. Enter
  goes to the next (newer) match and Shift+Enter to the previous (older)
  one. Tick **Match case** or **Regular expression** as needed. Esc closes
  the bar.
- **Edit › Copy** (Ctrl+C) copies the selected output.
- **Double-click** a word to select it. Right-click the selection for
  **Highlight**, which adds it to your [highlights](#highlights).
- **Saved output.** Each world's output is saved as it arrives, the last
  20,000 lines. When the tab opens again it shows the saved lines, then a
  grey line saying when they end.
- **Edit › Clear Output...** clears the current tab. For a world it also
  deletes the saved output, so it asks first. In the tf tab it just
  clears.

## The status line

The row under the tabs is tf's status line, as under the output in
terminal tf. The standard one shows, from the left: how many lines are
waiting (when output is paused), the world in the current tab, whether a
tf `read()` is waiting for input, how many other worlds have new text,
whether it is logging, and the time, updated each minute. (Its insert
and keypad fields are about terminal tf's input line, and stay empty
here.)

It is tf's own, so tf's commands change it:

- `/status_add`, `/status_rm` and `/status_edit` add, remove and change
  fields. For example, `/set hp=100` and then `/status_add hp:5` show the
  `hp` variable, kept up to date as it changes.
- `/set clock_format=%I:%M` shows the time with a 12-hour clock;
  `/status_rm @clock` removes it.
- `/set status_height=2` gives it a second row (`/status_add -r1 ...`
  puts fields there). tf doesn't allow fewer than one.
- `status_pad` is the character that fills the gaps (`_` unless you change
  it), and `status_attr` its colour and style.

It is drawn in the output's font and colours, and as wide as the output.

## Highlights

**Options › Highlights...** colours lines or parts of lines that match a
pattern. QtFugue turns each rule into a tf `/def` trigger, so it works just
like a hilite you would write by hand.

For each rule:

- **Pattern**: a regular expression. Tick **Ignore case** if needed.
- **Highlight**: the matched text, the whole line, or one bracketed group
  of the pattern.
- **Colour** and **Background**: any of tf's 256 colours. **Bold** and
  **Underline** are also available.
- **World**: all worlds, or just one.
- **Priority**: when rules overlap, the higher priority wins (tf's `-p`).
- **Try it**: paste lines from a world here to see which ones the rule
  matches.

QtFugue keeps the rules in its own settings. If tf found a `.tfrc`, a rule
can instead be saved in it (**Save in .tfrc**), as a `/def` line that
terminal tf reads too. The highlight `/def`s already in your `.tfrc` are
listed with **(.tfrc)** and can be edited here. If the `.tfrc` changed
since the dialog opened, QtFugue refuses to save over it.

### Highlighting a word from the output

Double-click a word in the output (or drag across a few), then right-click
and choose **Highlight "..."**. It is added to the list in **Options ›
Highlights...** as a rule for that text as whole words, in any case, on
every world, in bright yellow. New lines show it; lines already in the
output stay as they are. Change its colour or remove it in the same list.

### Names on your watchfor list

On worlds with a `watchfor` (`wf`) command, QtFugue highlights the names
on your watchfor list wherever they appear: whole words, whatever their
case. It's on unless you turn it off.

**Options › Watchfor Names...** turns it on or off and sets the look:
**Colour**, **Background**, **Bold** and **Underline**, as for
highlights. The default is bold bright cyan. A change shows at once.

After you log in to a world, QtFugue sends `wf #list` and hides the reply.
Worlds without watchfor answer `Huh?`, which is hidden too. When you run
`wf #list` yourself, the list is shown and the highlight follows it, so
after adding or removing a name, run `wf #list` once.

The work is done by the tf script `watchfor.tf` in tf's library, so it
works in terminal tf too: put `/load watchfor.tf` in the `.tfrc` it
reads, and `/set watchfor_attr=Cbrightgreen` (any tf attributes) before
it for another look. `/watchfor_list` shows the trigger kept for the
current world.

## Command buttons

The bar of buttons along the bottom of the window sends commands with one
click, to the world in the current tab. **View › Command Buttons** shows
or hides the bar.

Choose **Options › Command Buttons...**, or **Edit Buttons...** on the
bar, to add, remove, rename and reorder buttons. A button can send several
commands: put them on separate lines, or separate them with `%;` as in tf.
It can also run a tf macro.

## Macros

A macro sends a list of commands one at a time, waiting between them, and
stops early when one of its **stop words** shows up in the world's
output. Use it to walk a route and stop when a friend's name appears, or
to repeat something until a word says it's done.

Choose **Options › Macros...** (or **Macros › Edit Macros...**) to add,
remove and reorder macros. For each one:

- **Name**: as it appears in the Macros menu and on its button.
- **Commands**: one per line, or separated with `%;` as in tf. They are
  sent as if typed, so tf commands and tf's own macros (`/def`) work too.
- **Wait between commands**: in seconds, from 0.1. After the last command
  the macro watches for one more wait, so a stop word that the last
  command brings is still caught.
- **Stop words**: one per line. Each matches as a whole word in any case:
  `Bob` stops at "Bob arrives." but not at "Bobby arrives.". A line can be
  a phrase, such as `a dragon`.
- **Regular expressions**: treat each stop word as a regular expression
  instead, as in Highlights (case is ignored unless it has a capital
  letter).
- **Show with the command buttons**: put it on the Command Buttons bar
  too (which **Options › Macros...** then shows, if it was hidden).

To run a macro, choose it from the **Macros** menu or click its button.
It runs in the world of the current tab (in the tf tab, its commands run
as tf commands, and its stop words watch the tf tab), and stays with that world if you
change tabs. While it runs, its menu item and button show as pressed in
that world's tab. To stop it, choose it again, click its button again, or
choose **Macros › Stop Macro** (Ctrl+.).

When it stops, the tab says why, with how many commands it sent:

- `% Macro walk stopped: "Bob" appeared (3 of 7 commands sent).` QtFugue
  beeps too.
- `% Macro walk stopped (2 of 7 commands sent).` You stopped it.
- `% Macro walk stopped: the world disconnected (...)`
- `% Macro walk finished.`

Each world runs one macro at a time; starting another asks first.
Closing a world's tab stops its macro. Changes made in the dialog apply
from a macro's next run. The notes aren't saved with the world's output.

## Spelling

The spelling items appear in the Options menu when QtFugue was built with
Hunspell (see the README).

- **Options › Check Spelling as You Type** underlines misspelled words in
  the input box with a wavy red line. It is on until you turn it off.
- **Right-click an underlined word** for suggestions to replace it,
  **Add to Dictionary** (never mark it again) and **Ignore All** (don't
  mark it again until QtFugue closes).
- **Options › Check Spelling...** (F7) goes through the box word by word.
  For each word you can **Change** it (or **Change All** of it),
  **Ignore** it, **Ignore All** of it, or **Add to Dictionary**.
- **Options › Dictionary** lists the dictionaries QtFugue found, with the
  one in use ticked. Choose another to use it from now on.

Lines starting with `/` (tf commands), web addresses and words with
digits in them are never marked.

### Getting dictionaries

QtFugue uses Hunspell dictionaries: a pair of files such as `en_GB.dic`
and `en_GB.aff`.

- **Linux**: install your distribution's package, for example
  `hunspell-en-us` (Debian, Ubuntu), `hunspell-en-US` (Fedora) or
  `myspell-en_US` (openSUSE). QtFugue looks in `/usr/share/hunspell`,
  `/usr/share/myspell` and `~/.local/share/hunspell`.
- **Windows and macOS**: download a dictionary, for example from
  [LibreOffice's dictionaries](https://github.com/LibreOffice/dictionaries)
  or [wooorm/dictionaries](https://github.com/wooorm/dictionaries). Put
  its `.dic` and `.aff` files in the `dictionaries` folder of QtFugue's
  data folder (see below). On macOS, `~/Library/Spelling` works too.
- Anywhere: a folder named in the `DICPATH` environment variable, as
  Hunspell's own tools use it.

A dictionary you add while QtFugue is running appears in the Dictionary
menu the next time you open it. If you never choose one, QtFugue uses the
dictionary for your system's language, otherwise `en_US`, otherwise the
first one it finds.

## Fonts

**View › Font...** sets the font for the output and the input box. Only
fixed-width fonts are offered, since tf's output lines up in columns.

## Hover text

**Options › Show Hover Text** turns the explanations that pop up under the
mouse on or off, everywhere in QtFugue, including a link's address and a
tab's state.

## Keyboard shortcuts

| Keys                         | Does                                     |
|------------------------------|------------------------------------------|
| Enter                        | Send                                     |
| Shift+Enter                  | New line in the input box                |
| Up / Down, Ctrl+P / Ctrl+N   | Earlier / later lines sent               |
| Alt+P / Alt+N                | Earlier / later lines starting with what's typed |
| Page Up / Page Down          | Scroll the output                        |
| Ctrl+1 to Ctrl+6             | Send as Command, Say, Whisper, Page, Spoof, Shout |
| Ctrl+F                       | Find in the output                       |
| Ctrl+C                       | Copy                                     |
| F7                           | Check Spelling                           |
| Ctrl+.                       | Stop the macro running in this tab's world |
| Ctrl+Tab / Ctrl+Shift+Tab    | Next / previous tab                      |
| Ctrl+Q                       | Quit                                     |

On macOS, read Cmd for Ctrl in the menu shortcuts (Find, Copy, Quit).

## Starting QtFugue from a command line

```
qtfugue [--libdir DIR] [--config FILE] [--no-connect]
```

| Option                | Does                                                  |
|-----------------------|-------------------------------------------------------|
| `-L`, `--libdir DIR`  | Use DIR as tf's library folder (where `stdlib.tf` is) |
| `-f`, `--config FILE` | Load FILE instead of the `tfrc`; `""` for none        |
| `-n`, `--no-connect`  | Don't connect to the first world at startup           |
| `-h`, `--help`        | List the options                                      |
| `-v`, `--version`     | Show the version                                      |

## Where QtFugue keeps things

**Configuration folder**: QtFugue's settings (worlds, highlights,
buttons, macros, input formats, spelling, open tabs), and its own `tfrc`
if it has one.

| System  | Folder                                         | Settings file  |
|---------|------------------------------------------------|----------------|
| Linux   | `~/.config/qtfugue` (or `$XDG_CONFIG_HOME/qtfugue`) | `qtfugue.conf` |
| Windows | `%APPDATA%\QtFugue\QtFugue`                     | `qtfugue.ini`  |
| macOS   | `~/Library/Preferences/qtfugue`                | `qtfugue.conf` |

Earlier versions kept settings in `~/.config/QtFugue/QtFugue.conf` (in
the registry on Windows). The first time this version starts, it copies
them into its settings file, and leaves the old ones where they were.

**Data folder**:

- Linux: `~/.local/share/QtFugue/QtFugue`
- Windows: `%APPDATA%\QtFugue\QtFugue`
- macOS: `~/Library/Application Support/QtFugue/QtFugue`

The data folder holds:

| In the data folder | What                                                  |
|--------------------|-------------------------------------------------------|
| `scrollback/`      | each world's saved output                             |
| `input-history/`   | the lines you sent, per world (readable by you only)  |
| `dictionary.txt`   | words you added to the dictionary, one per line       |
| `dictionaries/`    | Hunspell dictionaries you installed yourself          |

A `.tfrc` is only changed when you save a world or highlight in it, and
a `~/.tfrc` not even then (see [Getting started](#getting-started)).

## Quitting

**World › Quit** (Ctrl+Q), closing the window, or typing `/quit`. If
worlds are still connected, QtFugue asks first.
