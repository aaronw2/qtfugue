# QtFugue help

QtFugue is a MUD and MUCK client: a window around
[TinyFugue](https://tinyfugue.sourceforge.net/) (tf), based on version
5.0 beta 8.
The window gives you tabs, menus, highlighting, buttons, spell checking
and saved output. Behind it is tf itself, so tf's `/commands`, triggers
and `.tfrc` files work too, when you want them.

- **This page** describes the window: what each part, menu and dialog does.
- **[Scripting QtFugue](scripting.md)** teaches tf's language, for `.tf`
  files and the `tfrc`.
- **Help › tf Help**, or `/help <topic>` in the **tf** tab, is tf's own
  reference for every command, function and variable.

## Contents

- [First steps](#first-steps)
- [The window](#the-window)
- [The menus](#the-menus)
- [Worlds](#worlds)
- [Tabs](#tabs)
- [Typing and sending](#typing-and-sending)
- [The output](#the-output)
- [The status line](#the-status-line)
- [Themes](#themes)
- [Highlights](#highlights)
- [Sounds](#sounds)
- [Watchfor names](#watchfor-names)
- [Command buttons](#command-buttons)
- [Shell commands](#shell-commands)
- [Macros](#macros)
- [Spelling](#spelling)
- [Accented letters and UTF-8](#accented-letters-and-utf-8)
- [The tfrc file](#the-tfrc-file)
- [Keyboard shortcuts](#keyboard-shortcuts)
- [New releases and problems](#new-releases-and-problems)
- [Starting QtFugue from a command line](#starting-qtfugue-from-a-command-line)
- [Where QtFugue keeps things](#where-qtfugue-keeps-things)

## First steps

1. Choose **Options › Worlds...** and click **Add**. Fill in **Name**,
   **Host** and **Port**. Add your **Character** and **Password** if you
   want to be logged in automatically. Click **OK**.
2. Choose **World › Connect** and the world's name. It opens in a tab of
   its own.
3. Type in the box at the bottom and press **Enter**.

To visit a server once without saving it, choose **World › Connect to
Address...** and type its host and port, such as `example.org 4201`.

If you already have a `.tfrc`, its worlds are there from the start, and
QtFugue connects to the first one when it opens, as terminal tf does.

## The window

```
┌──────────────────────────────────────────────────────────────┐
│ World  Edit  View  Macros  Options  Help                     │ menus
├──────────────────────────────────────────────────────────────┤
│ [ tf ][ mymuck ][ (other) • ]                                │ tabs
│                                                              │
│  Bob waves.                                                  │ output
│  Alice pages, "Hello!"                                       │
│                                                              │
│ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ ─ │ drag to resize
│ (•) Command ( ) Say ( ) Whisper ( ) Page ...       12 / 1024 │ send as, length
│ look at statue                                               │ input box
├──────────────────────────────────────────────────────────────┤
│ ____mymuck_________________________________(Active: 1)_14:05 │ status line
│ wa  wf  ws | Edit Buttons...                                 │ command buttons
└──────────────────────────────────────────────────────────────┘
```

From the top down:

| Part                | What it is for                                        | More |
|---------------------|-------------------------------------------------------|------|
| Tabs                | One per world, plus **tf** for tf's own messages      | [Tabs](#tabs) |
| Output              | What the world sends                                  | [The output](#the-output) |
| Send-as buttons     | Send a line as typed, or as a say, page and so on     | [Sending as](#sending-as-say-whisper-page-spoof-shout-or-ooc) |
| Length counter      | Bytes the world will get, and the most it takes       | [Line length](#line-length) |
| Input box           | Where you type                                        | [Typing](#typing-and-sending) |
| Status line         | The current world, activity elsewhere, the time       | [The status line](#the-status-line) |
| Command buttons     | Commands you send with one click                      | [Command buttons](#command-buttons) |

A world's prompt, when it sends one, appears above the send-as buttons.
The **tf** tab has no send-as buttons: what you type there goes to tf.

Rest the mouse on a button, tab or field for a short explanation. To stop
those popping up, untick **Options › Show Hover Text**.

## The menus

**World**

| Item | Does |
|------|------|
| Connect | Lists your worlds. Choose one to connect, or to go to its tab if it is already connected |
| Connect to Address... | Connects to a host and port you type |
| Disconnect | Disconnects the world in the current tab |
| Add World... | Adds a [world](#worlds), and checks its certificate |
| Delete World | Deletes one of your worlds, after asking |
| Load tf File... | Runs a file of tf commands (tf's `/load`). See [Scripting QtFugue](scripting.md) |
| Quit | Closes QtFugue. If worlds are connected, it asks first |

**Edit**

| Item | Does |
|------|------|
| Copy | Copies the text selected in the output |
| Find... | Opens the [search bar](#finding-text) under the output |
| Clear Output... | Empties the current tab. For a world, its saved output is deleted too, so it asks first |

**View**

| Item | Does |
|------|------|
| Theme | Picks the [colours](#themes) of the window and the output |
| Font... | Sets the font of the output, input box and status line. Only fixed-width fonts are listed, since MUD output lines up in columns |
| Next Tab, Previous Tab | Go to another tab |
| Command Buttons | Shows or hides the [button bar](#command-buttons) |

**Macros**

| Item | Does |
|------|------|
| *Your macros* | Runs one in the current tab's world; choose it again to stop it |
| Stop Macro | Stops the macro running in the current tab's world, or the command `/sh` is running |
| Edit Macros... | Opens the [Macros](#macros) dialog |

**Options**

| Item | Does |
|------|------|
| Worlds... | Adds, changes and removes [worlds](#worlds) |
| Highlights... | Colours text that matches a [rule](#highlights) |
| Watchfor Names... | Sets how names on your [watchfor list](#watchfor-names) look |
| Edit tfrc... | Opens the [tfrc](#the-tfrc-file) beside tf's help |
| Input Formats... | Changes what Say, Whisper, Page, Spoof, Shout and OOC send, and the [line limit](#line-length) |
| Command Buttons... | Changes the [button bar](#command-buttons) |
| Macros... | Opens the [Macros](#macros) dialog |
| Send Text as UTF-8 | Off for Fuzzball and other older servers. See [Accented letters](#accented-letters-and-utf-8) |
| Show Hover Text | Turns the pop-up explanations on or off |
| Sounds | Mutes [sounds](#sounds), sets their volume and their folder |
| Dock Icon When Text Arrives | On a Mac only: shows a badge, also bounces, or does nothing when text arrives while you use another program |
| Check Spelling as You Type | Underlines misspelled words in the input box |
| Check Spelling... | Goes through the input box word by word |
| Dictionary | Picks the [spelling](#spelling) dictionary |

The three spelling items appear only if QtFugue was built with Hunspell, and
Sounds only if it was built with Qt Multimedia.

**Help**

| Item | Does |
|------|------|
| QtFugue Help | Opens this page in a window of its own (F1) |
| Scripting Guide | Opens [Scripting QtFugue](scripting.md) there |
| tf Help | Shows tf's `/help` in the **tf** tab |
| Report a Bug... | Opens GitHub's page for it in your browser. See [New releases and problems](#new-releases-and-problems) |
| Request a Feature... | The same, for something QtFugue could do |
| Check for New Release... | Looks for a newer QtFugue now |
| Check Every Day | Turns the daily look for one on or off |
| About QtFugue | Shows the version |

On macOS, Quit and About are in the application menu.

## Worlds

**World › Add World...** asks for what a new world needs: a name for it, the
server's host and port, whether to connect securely (SSL/TLS) and verify the
server's certificate, and your character and password. Then it is in **World ›
Connect**. **World › Delete World** lists your worlds: choose one to delete it.

**Options › Worlds...** lists your worlds on the left. Click **Add** for a
new one, or select one to change it on the right. **Remove** deletes the
one selected. Nothing is saved until you click **OK** or **Apply**.

| Field | Meaning |
|-------|---------|
| Name | What its tab and the Connect menu call it. No spaces |
| Host, Port | The server, such as `example.org` and `4201` |
| Character, Password | The login sent when it connects. Leave them empty to log in yourself |
| Type | How to log in. `tiny` (or `tiny.muck` and so on) sends `connect <character> <password>`; `lp`, `diku` and `telnet` send them on separate lines. You can type a type of your own |
| Secure connection (SSL/TLS) | Encrypts the connection. The server must offer it on that port |
| Verify the server's certificate | Connects only if the server proves who it is. See below |
| Check Certificate... | Asks the server for its certificate now, and whether to trust it if it isn't valid |
| Keep the character and password in ... | Puts the login in your system's password manager. Shown only if QtFugue was built with support for one |
| Save in .tfrc | Keeps the world as an `/addworld` line in your [tfrc](#the-tfrc-file), marked **(.tfrc)** in the list. Otherwise QtFugue keeps it in its own settings |

A changed login is used the next time the world connects.

**Certificates.** With **Verify the server's certificate** ticked, QtFugue
checks the certificate when you add the world. Many MUDs use one they made
themselves (self-signed), which can't be verified. QtFugue then shows whose it
says it is, its dates and its SHA-256 fingerprint, and asks whether to trust it.

- If you can, compare the fingerprint with one the MUD publishes.
- Once you trust it, QtFugue connects only if the server shows that same
  certificate. If it ever shows another, QtFugue refuses. The server may have a
  new one, or someone may be in between. When you know it is the server's, click
  **Check Certificate...** in **Options › Worlds...** to trust the new one.
- With the box unticked, the connection is still encrypted, but nothing confirms
  who is at the other end.

New worlds have the box ticked; worlds already in your `.tfrc` don't.

**Passwords** kept with a world, in the `.tfrc` or in QtFugue's settings,
are plain text that anyone who can read the file can see. The password
manager keeps them encrypted. It is the Secret Service (GNOME Keyring,
KWallet) on Linux, the Keychain on macOS and the Credential Manager on
Windows, and it may ask you to unlock it when QtFugue starts.

**What isn't listed.** Worlds from other files your `.tfrc` loads, or
typed with `/addworld`, work and appear in **World › Connect**, but can't
be changed in this dialog. Terminal tf ignores certificate checking and
the password manager, which are QtFugue's own.

## Tabs

The **tf** tab is always there. It shows tf's own messages, and commands
for tf can go there. Each world you connect to gets a tab too. Drag tabs
to reorder them.

| Tab title | Meaning |
|-----------|---------|
| `name …`  | Connecting |
| `name`    | Connected |
| `(name)`  | Not connected |
| `name •`  | New text since you last looked |

If text arrives while you are using another program, QtFugue's taskbar icon
asks for attention. On a Mac, the Dock icon gets a badge with the number of
worlds that have new text. **Options › Dock Icon When Text Arrives** can make
it bounce too, or do nothing.

Click the cross on a tab to close it. If the world is connected, QtFugue
asks first, then disconnects. Tabs open when you quit come back next time
with their output, but aren't connected again by themselves.

## Typing and sending

| Key | Does |
|-----|------|
| Enter | Sends what you typed |
| Shift+Enter | Starts a new line. Each line is sent on its own |
| Up, Down | On the first or last line of the box: goes through lines you sent before |
| Ctrl+P, Ctrl+N | The same, from anywhere in the box |
| Alt+P, Alt+N | Goes only through sent lines that start with what you typed |
| Ctrl+A, Ctrl+E | Goes to the start or end of the box |
| Ctrl+U, Ctrl+K | Erases from the cursor back to the start, or on to the end |
| Ctrl+W | Erases the word before the cursor |
| Page Up, Page Down | Scrolls the output |

The editing keys are tf's, and work as in a bash shell. These are the rest
of them:

| Key | Does |
|-----|------|
| Ctrl+B, Alt+B | Back one character, or one word |
| Alt+F | Forward one word (Ctrl+F is Find) |
| Ctrl+D, Alt+D | Erases the next character, or the next word |
| Alt+Backspace | Erases the word before the cursor, stopping at punctuation |
| Ctrl+T | Swaps the two characters around the cursor |

Ctrl+Z brings back what you erased. To select everything, right-click the
box and choose **Select All**. A Mac has [keys of its own](#on-a-mac) for some
of these.

The last 500 lines you sent to each world are kept, also after you quit.
Drag the bar above the send-as buttons to make the box taller.

A line starting with `/` is a command for tf in every tab, such as
`/help` or `/recall 20`.

### Sending as say, whisper, page, spoof, shout or OOC

In a world's tab, the buttons above the input box choose what happens to
each line you send. Click one, or use its shortcut:

| Button  | Shortcut | Typing `Hi` sends |
|---------|----------|-------------------|
| Command | Ctrl+1   | `Hi`, just as typed |
| Say     | Ctrl+2   | `"Hi` |
| Whisper | Ctrl+3   | `whisper Bob=Hi` |
| Page    | Ctrl+4   | `page Bob=Hi`, or `page #mail Bob=Hi` with **Mail** ticked |
| Spoof   | Ctrl+5   | `spoof Hi` |
| Shout   | Ctrl+6   | `@shout Hi` |
| OOC     | Ctrl+7   | `;Hi` |

For Whisper and Page a **To** box appears for the name. For several people, type
their names with spaces between them: `Bob Alice`. The box remembers the last
20 you used.

Tick **Mail**, beside the box for Page, to leave a message for someone who isn't
connected. It stays ticked until you untick it or choose **Page ...** from the
output's menu, and is off when QtFugue starts.

These suit TinyMUCK and Fuzzball servers. For another server, choose
**Options › Input Formats...** and change them: `{text}` stands for what
you typed and `{to}` for the name or names. **Restore Defaults** brings these back.

OOC is for speaking out of character, where the server takes `;` for that.
On some servers `;` is a pose instead.

`@shout` comes with Fuzzball's starter database. Your server may call it
something else, not have it, charge for it or limit how often you use it.

### Line length

The counter at the right, such as `112 / 1024`, shows how many bytes the
world will receive for your longest line, and the most the server takes.
When a line reaches the limit, the counter and your text turn red. Set
**Line limit** in **Options › Input Formats...**.

## The output

- **Select a word** by double-clicking it, or drag across text. **Edit ›
  Copy** (Ctrl+C) copies it.
- **Just start typing** after clicking in the output: the letters go to the
  input box. Enter only goes back to the box, without sending.
- **Highlight it** from then on: right-click the selection and choose
  **Highlight "..."**. See [Highlights](#highlights).
- **Whisper to or page someone:** double-click their name, right-click it
  and choose **Whisper to ...** or **Page ...**. The send-as buttons and the
  **To** box are set for you; type the message and press Enter. What you
  send next goes to them too, until you click another send-as button.
- **Open a web address** by clicking it. Right-click it for **Open Link**
  and **Copy Link Address**.
- **Scroll** with the mouse, or Page Up and Page Down in the input box.

Colours from the server are shown as it sends them, with bold, italic,
underline and strikethrough.

Each world's last 20,000 lines are saved. When its tab opens again they
are shown first, followed by a grey line saying when they end.

### Finding text

**Edit › Find...** (Ctrl+F) opens a search bar under the output. **Enter**
goes to the next, newer match and **Shift+Enter** to the previous, older
one. Tick **Match case** or **Regular expression** to narrow the search.
**Esc** closes the bar.

## The status line

The line under the input box is tf's status line. From the left it shows
lines waiting when output is paused, the current tab's world, how many
other worlds have new text, whether a log is being written, and the time.

tf's commands change it. Type them in any tab, or put them in your
[tfrc](#the-tfrc-file) to keep them:

| Command | Does |
|---------|------|
| `/set clock_format=%I:%M` | 12-hour clock |
| `/status_rm @clock` | No clock |
| `/status_add -A@world hp:5` | Shows the variable `hp`, five columns wide |
| `/set status_height=2` | Adds a second row |

A script can keep such a variable up to date: see
[Showing a value on the status line](scripting.md#showing-a-value-on-the-status-line).

## Themes

**View › Theme** changes the colours at once, also of text already shown:

| Theme | Looks |
|-------|-------|
| Classic | Dark output in your desktop's own window. Colours are shown exactly as the server sends them |
| Dark, Light | The whole window |
| Solarized Dark, Solarized Light | The same, in softer colours |
| High Contrast | White and bright colours on black |

In every theme but Classic, a colour that would be hard to read on the
background is made darker or lighter until it isn't.

**Your own theme** is a text file whose name ends in `.theme`, in a folder
called `themes` in the [configuration folder](#where-qtfugue-keeps-things).
For example, `themes/Parchment.theme`:

```
base=Light
background=#fff8e7
foreground=#3b2f1e
color1=#aa0000
window=#e8dcc0
```

It appears in the menu without restarting QtFugue. Choose it again after
you change the file. What you leave out comes from the `base` theme, one of
those above (Dark if you don't say).

| Name | Colour of |
|------|-----------|
| `background`, `foreground` | The output and status line |
| `link` | Web addresses |
| `color0` to `color15` | The 16 standard colours: black, red, green, yellow, blue, magenta, cyan and white, then the bright ones |
| `window`, `windowText`, `button` | The window around the output. Not with `base=Classic` |
| `input` | The input box, lists and fields |
| `selection`, `selectedText` | Selected text |
| `legible` | Not a colour: `false` shows the server's colours exactly as sent |

## Highlights

A highlight shows text in a colour whenever it arrives.

**The quick way:** double-click a word in the output, right-click it and
choose **Highlight "..."**. It turns bright yellow in new lines, as a
whole word, in any case, on every world. Lines already shown don't change.

**Options › Highlights...** lists every rule, including those. Click
**Add**, or select a rule to change it. Untick a rule to turn it off
without deleting it.

| Field | Meaning |
|-------|---------|
| Pattern | What to look for, as a [regular expression](scripting.md#patterns). A plain word works as it is |
| Ignore case | Matches capitals and small letters alike |
| Highlight | What to colour: the matched text, the whole line, or one bracketed group of the pattern |
| Colour, Background | One of 16 colours, or **Other Colour...** for the nearest of tf's 256 |
| Bold, Underline | Added to the colour |
| Sound | Plays a [sound](#sounds) when the rule matches. **Volume** is for this rule only, as a percentage of the volume in **Options › Sounds**. **Play** lets you hear it |
| World | All worlds, or one |
| Priority | Where rules overlap, the higher number wins |
| Save in .tfrc | Keeps the rule in your [tfrc](#the-tfrc-file), where terminal tf sees it too. Such rules are marked **(.tfrc)** |
| Try it | Type or paste lines here to see what the rule matches |

Highlights written by hand in your `.tfrc` are listed here as well.

Some patterns to start from:

| Pattern | Finds |
|---------|-------|
| `\bBob\b` | Bob, but not Bobby |
| `\b(Bob\|Alice)\b` | Either name |
| `^\S+ pages` | Lines such as "Alice pages, ..." |
| `^\S+ whispers, "` | Lines such as `Alice whispers, "Hi"` |

## Sounds

QtFugue can play a sound when a [highlight](#highlights) matches, for example
when a friend's name appears or someone pages you:

1. Choose **Options › Sounds › Open Sounds Folder** and put sound files there
   (WAV, MP3, OGG, Opus, FLAC, M4A or AIFF). Three come with QtFugue:
   `psst.ogg`, a whispered "psst", `sniffs.ogg`, a dog's three quick
   sniffs, and `paper.ogg`, rustling paper.
2. In **Options › Highlights...**, select a rule and choose its **Sound**. A
   rule can have a sound and no colour.

For whispers, add a rule with the **Pattern** `^\S+ whispers, "` and the
**Sound** `psst.ogg`.

| In Options › Sounds | Does |
|---------------------|------|
| Mute | Plays nothing, and stops what is playing |
| Only When QtFugue Isn't the Active Window | Plays sounds only while you work in another program |
| Volume | For all sounds. Each highlight can also have its own |
| Open Sounds Folder | Shows the folder |
| Choose Sounds Folder... | Uses another folder |

In scripts and buttons, `/play page.wav` plays a file of that folder,
`/play -v50 page.wav` at half the volume, and `/play -s` stops.

Only files in that folder, and the three that come with QtFugue, are played, whatever a server sends, and at most 8
sounds in 10 seconds, so nobody can flood you with noise.

### Example: a page you see and hear, without the noise

This colours every page you get, and plays a sound for the first one. During
a conversation it stays quiet: the sound comes back only when at least 60
seconds have passed since it last played.

1. Put a sound file called `page.wav` in the sounds folder (**Options ›
   Sounds › Open Sounds Folder**).
2. Open **Options › Edit tfrc...** and add these lines:

```
/def -F -q -p10 -aBCbrightyellow -mregexp -t"^[^ ]+ pages" page_alert = \
    /if (time() - page_sound_time >= 60) \
        /set page_sound_time=$[time()]%; \
        /play page.wav%; \
    /endif
```

3. Save it, then restart QtFugue.

To try it without waiting for someone, type
`/trigger Alice pages, "Hello"` in the world's tab. You should hear the sound
the first time, and not when you repeat it at once. (`/trigger` shows no
text, so the colour appears only on a real page.)

| To change | Edit |
|-----------|------|
| How long it stays quiet | `60`, in seconds. `300` is five minutes |
| The colour | `brightyellow`. `B` before the `C` is bold. See [Colours and styles](scripting.md#colours-and-styles) |
| What counts as a page | The pattern after `-t`. Look at how your MUCK words it: this one matches lines such as "Alice pages, ..." |
| The sound | `page.wav` |

If you already have a highlight for pages with a sound of its own, set that
rule's **Sound** to **None**, or it plays every time. The quiet time can't be
set in the Highlights dialog, and a rule like this one isn't listed there.

While you are in another tab, the world's tab is marked when the page
arrives. While you are in another program, QtFugue's taskbar icon asks for
attention, or its Dock icon gets a badge. To hear pages only while you work in another program, tick
**Options › Sounds › Only When QtFugue Isn't the Active Window**. The sound
then also counts as played when it was left out, so the 60 seconds start
anyway. QtFugue doesn't show pop-up notifications on the desktop.

## Watchfor names

Some MUCKs have a `watchfor` (`wf`) command that tells you when friends
connect. On those, QtFugue highlights the names on your list wherever they
appear, in bold bright cyan.

**Options › Watchfor Names...** turns this on or off and sets the
**Colour**, **Background**, **Bold** and **Underline**.

QtFugue reads the list by sending `wf #list` after you log in, and hides
the reply. After you add or remove a name, type `wf #list` yourself once,
so the highlighting follows.

This is separate from [Highlights](#highlights), where you choose the
words yourself.

## Command buttons

The bar at the bottom sends a command to the current tab's world with one
click. It starts with `wa`, `wf` and `ws`.

Choose **Edit Buttons...** on the bar, or **Options › Command Buttons...**,
to change them. Each row has a **Label**, shown on the button, and a
**Command**. Separate several commands with `%;`, as in `north%;look`. A
tf command or macro, such as `/recall 20`, works too.

**To give a button a key**, select its row, click in **Key for the selected
button** and press the key, such as F5, Ctrl+G or Ctrl+Shift+L. The cross
in the field removes it. The key works from the input box, also while the
bar is hidden, and is shown when you rest the mouse on the button.

**To keep a button for one world**, select its row and choose the **World** it
is for. It then shows only in that world's tab. The others are for all worlds.

Buttons for different worlds can have the same key. If one for all worlds has
that key too, the world's own button goes first in its tab.

The number pad's digits and signs can be keys too, with Num Lock on: `8`
for `north`, say. They then no longer type, but the digits above the
letters do. Keys that type, and keys QtFugue already uses, are refused.

**View › Command Buttons** hides or shows the bar.

## Shell commands

`/sh command` runs a command on your computer and shows its output in the
window as it comes, for example `/sh date`. tf waits until it ends, as
TinyFugue does in a terminal; text from your worlds appears afterwards. To end
a command that takes too long, choose **Macros › Stop Macro** (Ctrl+.).

The command can't read the keyboard, so start a program that needs a terminal
in a window of its own, such as `/sh xterm -e vi notes.txt &`. `/sh` alone
opens a terminal window (on Linux, set `TERMINAL` in your environment to
choose which) and doesn't wait for it.

Triggers can't run commands, or read or write files: text from a server must
not be able to do that through a mistake in a script. If you have triggers
that run programs or open logs, put `/set server_access=on` in your tfrc, and
never put text from a world into such a command.

## Macros

A macro sends a list of commands one at a time, with a pause between them.
It can stop by itself when a word you choose turns up, such as a friend's
name while you walk a route.

Choose **Options › Macros...** and click **Add**:

| Field | Meaning |
|-------|---------|
| Name | Its name in the Macros menu |
| Commands | One per line, sent as if you typed them |
| Wait between commands | In seconds, from 0.1 |
| Stop words | One per line. Each is a whole word or phrase, in any case: `Bob` stops at "Bob arrives." but not "Bobby arrives." |
| Regular expressions | Treats each stop word as a [regular expression](scripting.md#patterns) |
| Show with the command buttons | Puts it on the button bar too |
| Key | Runs it, or stops it. As for [command buttons](#command-buttons) |
| World | All worlds, or one: then it shows only in that world's tab. Macros for different worlds can have the same name and key |

**To run one**, choose it from the **Macros** menu or click its button. It
runs in the current tab's world and stays with that world if you change
tabs. **To stop it**, choose it again or press **Ctrl+.** (full stop).

When it ends, the tab says why:

- `% Macro walk finished.`
- `% Macro walk stopped: "Bob" appeared (3 of 7 commands sent).`
- `% Macro walk stopped (2 of 7 commands sent).` You stopped it.
- `% Macro walk stopped: the world disconnected (...)`

After its last command a macro watches for one more pause, to catch a stop
word that command brings. Each world runs one macro at a time.

tf has macros of its own, made with `/def`. They can make decisions and
react to what the world sends: see [Scripting QtFugue](scripting.md). A
macro from this dialog can run one, by having `/name` as a command.

## Spelling

With **Options › Check Spelling as You Type** ticked, misspelled words in
the input box get a wavy red underline. Right-click one for suggestions,
**Add to Dictionary** (never mark it again) or **Ignore All** (not until
QtFugue is restarted).

**Options › Check Spelling...** (F7) goes through the box word by word:
**Change**, **Change All**, **Ignore**, **Ignore All** or **Add to
Dictionary**.

Lines starting with `/`, web addresses and words with digits aren't
checked.

**Options › Dictionary** picks the language. To add one, install a
Hunspell dictionary; it appears in the menu without restarting QtFugue:

- **Linux:** install a package such as `hunspell-en-us` (Debian, Ubuntu),
  `hunspell-en-US` (Fedora) or `myspell-en_US` (openSUSE).
- **Windows and macOS:** choose **Options › Dictionary › Download
  Dictionary...** and pick a language. QtFugue gets it from LibreOffice's
  collection and starts using it. For one that isn't listed, download its
  `.dic` and `.aff` file yourself, for example from [LibreOffice's dictionaries](https://github.com/LibreOffice/dictionaries),
  and put both in the `dictionaries` folder of QtFugue's
  [data folder](#where-qtfugue-keeps-things).

QtFugue also looks in the folder named by the `DICPATH` environment
variable.

## Accented letters and UTF-8

**Options › Send Text as UTF-8** decides how letters such as é, Ç or 日
are sent.

- **Off**, as it starts: right for Fuzzball and other older servers.
  Western European letters are sent as Latin-1. Curly quotes, long dashes
  and "…" become plain `'`, `"`, `-` and `...`. Anything else, such as
  Greek, Cyrillic, Chinese or emoji, is sent as `?`.
- **On**: for servers that use UTF-8. On Fuzzball it garbles capital
  accented letters, curly quotes and dashes for everyone.

Text from servers is shown correctly either way.

## The tfrc file

When QtFugue starts, tf runs the commands in a file called the `tfrc`.
You don't need one, but it is the place for scripts and settings of tf's
own. [Scripting QtFugue](scripting.md) explains what to write in it.

**Options › Edit tfrc...** opens it, with tf's help on the right. The help
follows the word at the cursor; press **F1** to show it at once, or type a
topic in **Help on**. **Save** keeps a backup of the old file. Changes
take effect the next time QtFugue starts.

For a file to start from, with worlds, highlights, a page alert, commands and
keys, see
[example.tfrc](https://github.com/aaronw2/qtfugue/blob/main/docs/example.tfrc).

**Which file is it?** QtFugue uses the `tfrc` in its own
[configuration folder](#where-qtfugue-keeps-things). Until there is one,
it reads terminal tf's: `~/.tfrc` or `~/tfrc`, or one in the current
folder. The first time you save a change, QtFugue writes its own copy and
uses that from then on. Your `~/.tfrc` stays as it was.

To keep sharing one file with terminal tf, put just this line in QtFugue's
`tfrc`. Worlds and highlights in the shared file can then only be changed
by editing it:

```
/load ~/.tfrc
```

If another program changes the file while you are editing it, QtFugue
refuses to save over it.

## Keyboard shortcuts

| Keys | Does |
|------|------|
| Enter | Send |
| Shift+Enter | New line in the input box |
| Up / Down, Ctrl+P / Ctrl+N | Earlier / later lines sent |
| Alt+P / Alt+N | Earlier / later lines starting with what's typed |
| Page Up / Page Down | Scroll the output |
| Ctrl+A / Ctrl+E | Start / end of the input box |
| Ctrl+U / Ctrl+K | Erase to the start / to the end |
| Ctrl+W | Erase the word before the cursor |
| Ctrl+1 to Ctrl+7 | Send as Command, Say, Whisper, Page, Spoof, Shout, OOC |
| Ctrl+F | Find in the output |
| Ctrl+C | Copy |
| Ctrl+. | Stop the macro in this tab's world |
| F1 | QtFugue Help |
| F7 | Check Spelling |
| Ctrl+Tab / Ctrl+Shift+Tab | Next / previous tab |
| Ctrl+Q | Quit |

You can add keys of your own for [command buttons](#command-buttons) and
[macros](#macros). [Typing and sending](#typing-and-sending) has more
editing keys.

### On a Mac

QtFugue uses the Mac's usual keys. Read **Cmd** for Ctrl in the table above and
in the rest of this help, except for these:

| Keys | Does |
|------|------|
| Cmd+Left / Cmd+Right | Start / end of the line |
| Option+Left / Option+Right | Back / forward one word |
| Cmd+Up / Cmd+Down | Start / end of the input box |
| Option+Delete | Erase the word before the cursor |
| Cmd+A | Select everything in the input box |
| Control+Tab / Control+Shift+Tab | Next / previous tab (also Cmd+} and Cmd+{) |
| Cmd+? | QtFugue Help (also F1) |
| Cmd+: | Check Spelling (also F7) |
| Control+P / Control+N | Earlier / later lines sent |
| Control+Option+P / Control+Option+N | Earlier / later lines starting with what's typed |
| Control+A, E, B, F, D, K, T | As in other Mac programs: start, end, back, forward, erase the next character, erase to the end, swap two characters |
| Control+U / Control+W | Erase to the start / the word before the cursor, as in Terminal |

Option with a letter types a special character, as everywhere on a Mac.

## New releases and problems

Once a day, QtFugue asks GitHub whether there is a newer release. If there
is, a window shows what's new in it since the version you have. Nothing about
you or your worlds is sent, though GitHub sees your network address, as any
website does. Untick **Help › Check Every Day** to stop this. **Help › Check for New
Release...** looks at once.

| You have | The button does |
|----------|-----------------|
| Windows, from the setup program | Downloads the new one, closes QtFugue and starts it |
| A Mac | Downloads the disk image to your Downloads folder and opens it. Quit QtFugue, then drag the new one to Applications |
| Linux, from QtFugue's packages for Debian, Ubuntu, openSUSE Tumbleweed or Fedora | Downloads the new packages and installs them. Your system asks for an administrator's password. Then quit QtFugue and start it again |
| Any other, such as the Windows `.zip` or one you built | There is only **Release Page**, which has the files |

Every download is checked against the checksum GitHub has for it. **Skip This
Release** keeps quiet until the next one; **Later** reminds you tomorrow. Your
settings stay as they are.

**To report a problem or ask for something new**, choose **Help › Report a
Bug...** or **Request a Feature...**. Your browser opens a form on GitHub, with
the versions of QtFugue and your system filled in. Nothing is sent until you
submit it there. You need a GitHub account, and everyone can read what you
write, so leave out passwords.

## Starting QtFugue from a command line

```
qtfugue [--libdir DIR] [--config FILE] [--no-connect]
```

All of them can be left out:

| Option | Does |
|--------|------|
| `-n`, `--no-connect` | Doesn't connect to the first world at startup |
| `-f`, `--config FILE` | Runs FILE instead of the `tfrc`; `""` for none |
| `-L`, `--libdir DIR` | Uses DIR as tf's library folder (where `stdlib.tf` is) |
| `-h`, `--help` | Lists the options |
| `-v`, `--version` | Shows the version |

## Where QtFugue keeps things

**Configuration folder**: your settings, QtFugue's own `tfrc` if it has
one, your [themes](#themes) and your `sounds` folder.

| System  | Folder | Settings file |
|---------|--------|---------------|
| Linux   | `~/.config/qtfugue` | `qtfugue.conf` |
| Windows | `%APPDATA%\QtFugue\QtFugue` | `qtfugue.ini` |
| macOS   | `~/Library/Preferences/qtfugue` | `qtfugue.conf` |

You can run QtFugue twice at the same time. What you save in one, such as
worlds, highlights, buttons, macros and options, is used in the other about a
second later, without disturbing what you type there. Other changes to the
`tfrc` are used when QtFugue starts again; a note in the **tf** tab says so. A
character or password changed in the password manager also needs a restart. If
you save a list in one while its window is open in the other, the other asks
before it replaces the list. The lines you typed and the saved output aren't
shared this way, so open each world in only one of them.

**Data folder**:

| System  | Folder |
|---------|--------|
| Linux   | `~/.local/share/QtFugue/QtFugue` |
| Windows | `%APPDATA%\QtFugue\QtFugue` |
| macOS   | `~/Library/Application Support/QtFugue/QtFugue` |

| In the data folder | What |
|--------------------|------|
| `scrollback/`      | Each world's saved output |
| `input-history/`   | The lines you sent to each world (only you can read them) |
| `dictionary.txt`   | Words you added to the dictionary |
| `dictionaries/`    | Hunspell dictionaries you installed yourself |
