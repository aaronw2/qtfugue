# Scripting QtFugue

QtFugue is based on [TinyFugue](https://tinyfugue.sourceforge.net/) (tf)
5.0 beta 8, and runs its scripting language. With it you can make
new commands, react to what a world sends, run things on a timer, and
keep track of values. Scripts are plain text files, usually named
`something.tf`.

This guide teaches the parts you are likely to need. For every option of
a command, type `/help` and its name in the **tf** tab, as in `/help /def`.
For the window itself, see [QtFugue help](help.md).

## Contents

- [Where scripts go](#where-scripts-go)
- [Your first script](#your-first-script)
- [How a script is written](#how-a-script-is-written)
- [Substitutions](#substitutions)
- [Variables](#variables)
- [Expressions](#expressions)
- [Decisions and loops](#decisions-and-loops)
- [Functions](#functions)
- [Triggers](#triggers)
- [Patterns](#patterns)
- [Colours and styles](#colours-and-styles)
- [Hooks: reacting to events](#hooks-reacting-to-events)
- [Timers](#timers)
- [Working with several worlds](#working-with-several-worlds)
- [Files and logs](#files-and-logs)
- [Showing a value on the status line](#showing-a-value-on-the-status-line)
- [Scripts inside scripts](#scripts-inside-scripts)
- [Trying things out and finding mistakes](#trying-things-out-and-finding-mistakes)
- [Staying safe](#staying-safe)
- [What differs from terminal tf](#what-differs-from-terminal-tf)
- [A complete example](#a-complete-example)
- [Quick reference](#quick-reference)

## Where scripts go

| To... | Do this |
|-------|---------|
| Try one command | Type it in the input box of any tab |
| Run a file once | **World › Load tf File...**, or `/load` and its name |
| Run it every time QtFugue starts | Put it in the `tfrc` (**Options › Edit tfrc...**), or put a `/load` line for the file there |
| Run a script command with a click | Make a command button whose command is `/name` |

A short script can go straight in the `tfrc`; there is an
[example](https://github.com/aaronw2/qtfugue/blob/main/docs/example.tfrc) to
start from. For a longer one, keep a
file of its own and add one line to the `tfrc`:

```
/load ~/muck/myscripts.tf
```

After changing a file, load it again. A macro with the same name replaces
the old one, and tf says so.

## Your first script

Put this in a file called `first.tf`, and load it with **World › Load tf
File...**:

```tf
; greet someone by name, or everyone
/def greet = :waves to %{1-everyone}.
```

Now `/greet Bob`, typed in a world's tab, sends `:waves to Bob.` to the
world, and `/greet` alone sends `:waves to everyone.`

- `/def` makes a **macro**: a command of your own.
- `greet` is its name, so you run it as `/greet`.
- Everything after `=` is its **body**: what it does.
- `%{1-everyone}` is the first word after `/greet`, or `everyone` if there
  isn't one.

These macros are different from those in **Options › Macros...**, which
are lists of commands sent with a pause between them.

## How a script is written

**Text or command.** A line starting with `/` is a command for tf.
Anything else is sent to the world, just as if you had typed it.

**Comments.** Lines starting with `;` are ignored. So are empty lines.

**Several commands** in one macro are separated with `%;`:

```tf
/def bye = say Good night!%; QUIT
```

**Long lines** continue on the next line after a `\`. It must be the very
last character, with no space after it. The spaces that start the next
line are dropped:

```tf
/def home = \
    say Heading home.%;\
    north%;\
    north%;\
    east
```

Forgetting a `%;` or a `\` is the most common mistake. Every line but the
last needs `%;\` at its end. The next line then starts a new command.

**To send text that starts with `/`**, use `/send`, as in
`/send /me waves`. Without it, tf takes the line for a command.

## Substitutions

Before a macro's body runs, tf replaces these:

| Write | Get |
|-------|-----|
| `%{1}`, `%{2}`, ... | The first, second, ... word given to the macro |
| `%{*}` | All of them |
| `%{-1}` | All but the first |
| `%{L}` | The last |
| `%{#}` | How many there are |
| `%{1-text}` | The first word, or `text` if there isn't one |
| `%{name}` | The variable `name` |
| `%{P0}`, `%{P1}`, ... | What a regular expression matched, and its bracketed groups |
| `%{PL}`, `%{PR}` | What was left and right of the match |
| `%{?}` | The result of the last command |
| `$[expression]` | The value of an [expression](#expressions) |
| `$(/command)` | What a command would have shown |
| `${name}` | The body of the macro `name` |
| `%%`, `$$`, `\\` | A plain `%`, `$` or `\` |

For example:

```tf
/def tell = page %{1}=%{-1}
/def age = say I was born in 1990, so I turn $[ftime("%Y") - 1990] this year.
```

`/tell Bob see you at ten` sends `page Bob=see you at ten`.

Inside `$[...]` tf leaves `%` alone, so `"%Y"` works there as it is.
Elsewhere in a body, double it, or tf looks for a variable called `Y`.

Substitution happens in macro bodies, not in lines you type or in the
`tfrc` outside a `/def`. To use it there, put `/eval` in front:

```
/eval /echo It is $[ftime("%H:%M")].
```

## Variables

| Command | Does |
|---------|------|
| `/set name=value` | Sets a variable for the whole session. No spaces around `=` |
| `/let name=value` | Sets one that exists only until the macro ends |
| `/set name` | Shows it |
| `/unset name` | Removes it |
| `/test name := expression` | Sets it to the value of an expression |

Names may have letters, digits and `_`, and capitals matter: `HP` and `hp`
are different. Use `/let` inside macros, so they don't change each other's
variables by accident.

```tf
/set visits=0
/def visit = \
    /test visits := visits + 1%;\
    /echo Visits so far: %{visits}
```

Many of tf's own settings are variables too. `/help special variables`
lists them.

Variables are forgotten when QtFugue closes. Set those you want every
time in the `tfrc`.

## Expressions

Expressions go in `$[...]`, in the condition of `/if` and `/while`, and
after `/test` and `/return`. Inside one, write a variable's name without
`%`, and the macro's words as `{1}`, `{2}`, `{*}`. Text goes in quotes.

| Operator | Meaning |
|----------|---------|
| `+ - * /` | Arithmetic. Between whole numbers `/` drops the remainder: `7 / 2` is `3` |
| `== != < <= > >=` | Compare **numbers** |
| `=~` `!~` | **Text** is the same, isn't the same. Capitals matter |
| `=/` `!/` | Text matches, doesn't match a [glob pattern](#patterns). Capitals don't matter |
| `&` `\|` `!` | And, or, not |
| `a ? b : c` | `b` if `a` is true, else `c` |
| `:=` | Sets a variable |

Two mistakes to avoid:

- Comparing text with `==`. It turns both sides into numbers, and any two
  words become `0` and so are "equal". Use `=~`.
- `"a" + "b"` adds numbers. Join text with `strcat("a", "b")`.

## Decisions and loops

```tf
/def hurt = \
    /if ({1} < 20) \
        say I need a healer!%;\
    /elseif ({1} < 50) \
        say Just a scratch.%;\
    /else \
        say Never better.%;\
    /endif
```

There is no `%;` right after a condition or after `/else`, but there is
one at the end of each command, and one after `/endif` if more follows.

A loop repeats while its condition is true:

```tf
/def countdown = \
    /let n=%{1-3}%;\
    /while (n > 0) \
        say %{n}...%;\
        /let n=$[n - 1]%;\
    /done%;\
    say Go!
```

`/countdown 3` sends `say 3...`, `say 2...`, `say 1...` and `say Go!`.
`/break` leaves a loop early.

To do something to each word you were given, use `/shift`, which drops the
first one:

```tf
/def waveall = \
    /while ({#}) \
        wave %{1}%;\
        /shift%;\
    /done
```

QtFugue's window stays usable while a script runs, but worlds and commands
wait for it. If a loop never ends, they wait until you close QtFugue, so
make sure its condition can become false.

## Functions

A macro can give back a value with `/return`, and then be used in
expressions:

```tf
/def percent = /return 100 * {1} / {2}
/def health = say I am at $[percent({1}, {2})] percent.
```

`/health 30 40` sends `say I am at 75 percent.` With `/result` instead of
`/return`, the macro also shows its value when you run it as a command.

Some of tf's built-in functions:

| Function | Gives |
|----------|-------|
| `strlen(s)` | The length of `s` |
| `substr(s, from, n)` | `n` characters of `s`, counting from 0 |
| `strstr(s, t)` | Where `t` is in `s`, or `-1` |
| `strcat(a, b, ...)` | The texts joined |
| `replace(old, new, s)` | `s` with every `old` changed to `new` |
| `toupper(s)`, `tolower(s)` | `s` in capitals or small letters |
| `pad(s, n)` | `s` filled with spaces to `n` columns, text at the right; `-n` for the left |
| `regmatch(pattern, s)` | Whether `s` matches. Sets `%{P0}`, `%{P1}` and so on |
| `rand(a, b)` | A random whole number from `a` to `b` |
| `mod(a, b)`, `trunc(x)`, `abs(x)` | Remainder, whole part, size |
| `time()`, `ftime(format)` | The time, and the time as text |
| `world_info("name")` | The current world's name; also `"host"`, `"port"`, `"character"`, `"type"` |
| `fg_world()` | The world in the tab you are looking at |
| `is_connected("name")` | Whether a world is connected |
| `echo(s, attributes)`, `send(s, world)` | Show or send text |

`/help functions` lists all of them.

## Triggers

A trigger is a macro that runs by itself when a line arrives. `-t` gives
the [pattern](#patterns) to wait for:

```tf
/def -t"* waves to you." waveback = wave %{1}
```

When `Bob waves to you.` arrives, this sends `wave Bob`. In a trigger,
`%{1}`, `%{2}` and so on are the words of the line.

A regular expression can pick out parts of a line. `%{P1}` is the first
bracketed group:

```tf
/def -mregexp -t"^(\w+) asks, \"where are you\\?\"" whereami = \
    page %{P1}=I'm in the library.
```

**Options of `/def`**, written before the name with no space after the
letter:

| Option | Meaning |
|--------|---------|
| `-t"pattern"` | Run when a line matches |
| `-mregexp`, `-mglob`, `-msimple` | The kind of pattern. `glob` if you don't say |
| `-a` and attributes | Show the line with a style, as in `-aCred`. `-ag` hides ("gags") it |
| `-P` and a part | Style only part of the line, as in `-P1Cgreen` for group 1 |
| `-w` and a world | Only lines from that world |
| `-p` and a number | Priority. The highest match runs first |
| `-F` | Fall through: let lower-priority triggers match the line too |
| `-n1` | Delete the trigger after it ran once (any number) |
| `-c50` | Run only half the time (any percentage) |
| `-E"expression"` | Match only while the expression is true |
| `-q` | Quiet: don't count it as activity in background worlds |
| `-h"EVENT"` | Run at an [event](#hooks-reacting-to-events) instead |

**Only one trigger normally runs for a line**: the one with the highest
priority, or one picked at random when several share it. Add `-F` to those
that should let others run too. Colour-only triggers nearly always want it.

**Show the line differently.** `/substitute` replaces it:

```tf
/def -mregexp -t"^\\[OOC\\] (.*)" ooc = /substitute -aCcyan (ooc) %{P1}
```

**Hide lines** you don't want to see. They need no body:

```tf
/def -ag -t"* has connected." noconnects
```

**Turn one off** with `/undef name`. `/list -t` shows all your triggers.

For a trigger that plays a sound, but not again and again, see
[the page example](help.md#example-a-page-you-see-and-hear-without-the-noise)
in the help.

## Patterns

**Glob** patterns, the normal kind, must match the **whole line**. Capitals
don't matter.

| Write | Matches |
|-------|---------|
| `*` | Anything, also nothing |
| `?` | Any one character |
| `[abc]`, `[a-z]`, `[^0-9]` | One of these, a range, none of these |
| `{Bob\|Alice}` | One of these, as a whole word |
| `\*` | A real `*` |

**Regular expressions** (`-mregexp`) may match **anywhere** in the line.
Capitals matter only if the pattern has a capital letter; start it with
`(?i)` to ignore them anyway.

| Write | Matches |
|-------|---------|
| `^`, `$` | The start, the end of the line |
| `.` | Any one character |
| `\w` `\d` `\s` `\S` | A letter or digit, a digit, a space, anything but a space |
| `\b` | The edge of a word |
| `x*` `x+` `x?` | `x` any number of times, at least once, at most once |
| `(...)` | A group, for `%{P1}` |
| `(a\|b)` | `a` or `b` |
| `\.` `\?` `\(` | A real full stop, question mark, bracket |

| Glob | The same as a regular expression |
|------|------|
| `*dragon*` | `dragon` |
| `*{dragon}*` | `\bdragon\b` |
| `Bob *` | `^Bob ` |

Inside `"..."`, write `\"` for a quote and `\\` before a special character
you mean literally, as in the examples above. `\w`, `\d` and `\b` are fine
with one `\`.

The pattern boxes in QtFugue's Highlights and Macros dialogs take regular
expressions too, without the quotes and the doubled `\\`.

Glob and regexp patterns aren't tried on lines longer than 8192 bytes, so that
a server can't hang QtFugue with an enormous line. Simple and substr patterns
are.

## Colours and styles

Attributes are letters after `-a`, or after the part in `-P`:

| Letter | Style | | Letter | Style |
|--------|-------|-|--------|-------|
| `B` | Bold | | `C` + colour | Text colour |
| `u` | Underline | | `Cbg` + colour | Background |
| `i` | Italic | | `g` | Hide the line |
| `s` | Strikethrough | | `b` | Beep |
| `r` | Reversed | | `h` | Your highlight style (`%hiliteattr`) |

Colours are `red`, `green`, `yellow`, `blue`, `magenta`, `cyan`, `white`,
`black` and `gray`; the brighter `brightred` and so on; `rgb000` to
`rgb555`; `gray0` to `gray23`; or any colour as `#ff8000`. Put a comma
after a colour when more follows: `-aCyellow,B`.

```tf
/def -F -aBCyellow -t"*dragon*" dragons
/def -F -mregexp -P1Cbrightgreen -t"^(\S+) says," speakers
/def warn = /echo -aC#ff8000 -- %{*}
/def welcome = /echo -p Hello, @{Cgreen}friend@{n}!
```

`/echo` shows text only to you. With `-p`, `@{...}` changes the style
partway and `@{n}` ends it.

Simple highlights are easier to make in **Options › Highlights...**.

## Hooks: reacting to events

A hook is a macro that runs when something happens in tf. Use `-h` with
the event's name:

```tf
/def -F -h"CONNECT" greeting = /echo -aCgreen Connected to %{1}.
/def -F -hDISCONNECT farewell = /echo -aCred Lost %{1}.
```

The events you are most likely to use:

| Event | When | `%{1}` and on |
|-------|------|---------------|
| `CONNECT` | A world has connected | Its name |
| `LOGIN` | tf logs in to a world that has a character and password | Its name |
| `DISCONNECT` | A connection ended, but not by your `/dc` | Its name, the reason |
| `CONFAIL` | A connection failed | Its name, the reason |
| `WORLD` | You went to another world | Its name |
| `ACTIVITY` | Text arrived in a world you aren't looking at | Its name |
| `SEND` | You are sending a line | The line |
| `PROMPT` | The world sent a prompt | The prompt |

Keep `-F` on hooks for `CONNECT`, `LOGIN` and other events tf itself
handles, so tf's own hook runs too. `/help hooks` lists every event.

A `SEND` hook catches what you type. This one makes `gt` a shortcut:

```tf
/def -mglob -h"SEND gt *" grouptalk = /send pose says to the group, "%{-1}"
```

`/send` doesn't run `SEND` hooks, so this can't catch its own output.

## Timers

```
/repeat -60 10 look
```

This sends `look` every 60 seconds, 10 times, starting in a minute.
Give `i` instead of `10` to go on until you stop it. With a count of `1`,
it runs something once, later:

```tf
/def tea = /repeat -0:03:00 1 /echo -aBCyellow,b Tea is ready!
```

The commands for timers:

| Command | Does |
|---------|------|
| `/repeat -time count command` | Runs `command` that often. The time is in seconds, or `h:mm`, or `h:mm:ss` |
| `/repeat -wname -60 i look` | Always sends to the world `name`. Without it, to the tab you are in at that moment |
| `/ps` | Lists running timers, with their numbers |
| `/kill number` | Stops one |

**There is no "sleep".** A macro can't pause halfway. Put the rest of the
work in a `/repeat ... 1`, or better, wait for the world's answer with a
[trigger](#triggers).

## Working with several worlds

A trigger's commands go to the world the line came from, also when you are
looking at another tab. `/repeat` without `-w` is the exception.

| Write | Does |
|-------|------|
| `${world_name}` | The current world's name in a body. Note `$`, not `%` |
| `/send -wname text` | Sends to the world `name` |
| `/send -W text` | Sends to every connected world |
| `/connect name`, `/dc name` | Connects, disconnects |
| `/def -wname ...` | A trigger or hook for that world only |

```tf
/def -F -mregexp -t"^(\w+) pages" pagealert = \
    /if (world_info("name") !~ fg_world()) \
        /echo -aBCcyan %{P1} paged you on ${world_name}.%;\
    /endif
```

## Files and logs

| Command | Does |
|---------|------|
| `/load file` | Runs the commands in a file |
| `/log -wname file` | Adds that world's output to a file |
| `/log -wname off` | Stops |
| `/recall 20` | Shows the last 20 lines again |
| `/recall /10 *dragon*` | Shows the last 10 lines that match |
| `/quote -1 say '"poem.txt"` | Says each line of a file, a second apart |
| `/quote -S -decho '"notes.txt"` | Shows a file to yourself, at once |
| `/test fwrite("notes.txt", "a line")` | Adds a line to a file |

Files are looked for in the folder QtFugue was started in, so it is safest
to give the whole path. `~` is your home folder. You don't need a log just
to keep output: QtFugue saves each world's last 20,000 lines by itself.

```tf
/def note = \
    /test fwrite(filename("~/notes.txt"), strcat(ftime("%%Y-%%m-%%d %%H:%%M "), {*}))
```

## Showing a value on the status line

Suppose the world sends a line such as `HP: 52/80` now and then. This
keeps the number on the status line:

```tf
/set hp=?
/def -F -mregexp -t"^HP: (\d+)/(\d+)" hpwatch = /set hp=%{P1}/%{P2}
/status_add -A@world hp:7
```

`hp:7` shows the variable `hp` in 7 columns, kept up to date as it
changes. `-A@world` puts it after the world's name. `/status_rm hp` takes it off.

## Scripts inside scripts

`/repeat` and `/for`, and a `/def` inside a macro, hold a script of their
own. tf replaces things once when the outer macro runs, and again when the
inner one does. Double the sign for whatever belongs to the **inner**
script: `%%` for `%`, `$$` for `$`, and `\\` for `\`.

```tf
; /follow Bob  - go where Bob goes, until /undef following
/def follow = \
    /def -mregexp -t"^%{1} goes (\\w+)" following = %%{P1}
```

Here `%{1}` is replaced when you type `/follow Bob`. `%%{P1}` becomes
`%{P1}`, and waits for a line that matches. `\\w` becomes `\w`.

`%%;` likewise separates commands of the inner script, while `%;` ends it:

```tf
/def later = /repeat -5 1 say One.%%; say Two.%; /echo Saying it in 5 seconds.
```

Two levels deep is about as far as it stays readable. Beyond that, give
the inner part a name with its own `/def`, and run that.

## Trying things out and finding mistakes

**A practice world.** This makes a world that isn't a server: it sends
back whatever you send it. It gets a tab of its own, and you can type
lines there to see your triggers at work without bothering anyone:

```
/addworld -e practice
/connect practice
```

These show what is going on:

| Command | Shows |
|---------|-------|
| `/trigger -n some line` | Which triggers would match the line, without running them |
| `/trigger some line` | Runs them, as if the line had arrived |
| `/list greet` | The definition of `greet`, as tf understood it |
| `/list -t` | All triggers |
| `/set name` | A variable's value |
| `/eval /echo $[...]` | An expression's value |
| `/set mecho=on` | Each command a macro runs. `/set mecho=off` ends it |
| `/set defcompile=on` | Mistakes when a macro is defined, not when it first runs |

When something goes wrong:

| What you see | What to look for |
|--------------|------------------|
| `No such command or macro` | A misspelled name, or text starting with `/` that you meant to send |
| Commands sent to the world as text | A missing `%;` before a `/command` |
| Half of a macro is missing | A space after a `\` at the end of a line, or no `\` |
| A trigger never runs | A glob must match the whole line: add `*`. Or a trigger with a higher priority took the line: add `-F` to that one |
| `%{P1}` is empty | The trigger needs `-mregexp`. Inside `/repeat` or an inner `/def`, write `%%{P1}` |
| A trigger keeps setting itself off | Its own output matches its pattern. Start the pattern with `^` and be more exact |

## Staying safe

Anyone on a world can choose what text you receive, and so what your
triggers see.

- **Don't use `/eval` on text from the world.** Someone could make it run
  commands on your computer, since tf can run programs (`/sh`) and write
  files.
- Begin trigger patterns with `^`, so that nobody can set them off by
  saying the words in the middle of a line.
- If you share a script, check it for passwords first. A `tfrc` with
  `/addworld` lines may have them.
- Read a script from someone else before you load it.

## What differs from terminal tf

Scripts written for TinyFugue 5 nearly always work as they are.

- Screen settings (`visual`, `isize`, `scroll` and so on) are accepted but
  change nothing: the window arranges itself.
- `/bind` doesn't add keys. The input box has [its own](help.md#keyboard-shortcuts).
  Make a command button instead.
- `/suspend` isn't available.
- Regular expressions are Qt's, which are compatible with Perl's, like
  tf's own.
- Colours can be any `#rrggbb`, and there is italic (`i`) and
  strikethrough (`s`).
- Macros whose names start with `qtfugue_` or `watchfor_` are QtFugue's.
  Use other names for yours.

## A complete example

This keeps an eye out for friends: it notes when they arrive, greets each
one once, and can tell you who has been by.

```tf
;;;; friends.tf - greet friends when they arrive
;;;; /friends       who has been seen
;;;; /friends_reset forget them

; friends' names, separated with |
/set friend_names=Bob|Alice|Zed
/set friends_seen=

; "Bob has arrived."  -F lets other triggers see the line too
/def -F -p5 -mregexp -aBCbrightgreen -t"^(\w+) has arrived\\." friend_arrives = \
    /if ({P1} =/ strcat("{", friend_names, "}")) \
        /friend_seen %{P1}%;\
    /endif

/def friend_seen = \
    /if (friends_seen !/ strcat("*{", {1}, "}*")) \
        /set friends_seen=%{friends_seen} %{1}%;\
        /repeat -w${world_name} -2 1 wave %{1}%;\
    /endif

/def friends = \
    /if (friends_seen =~ "") \
        /echo No friends so far.%;\
    /else \
        /echo -aCbrightgreen Seen:%{friends_seen}%;\
    /endif

/def friends_reset = /set friends_seen=
```

- `{P1} =/ "{Bob|Alice|Zed}"` asks whether the name is one of the list,
  using a glob pattern.
- `/friend_seen` is a macro of its own, so the trigger stays short and you
  can try it by hand: `/friend_seen Bob`.
- The green is for every arrival, friend or not, since the colour belongs
  to the trigger.
- The 2-second `/repeat` makes the wave look less like a robot's. Its `-w`
  sends it to the right world even if you change tabs meanwhile.

## Quick reference

| Command | Does |
|---------|------|
| `/def name = body` | Makes a macro |
| `/undef name` | Removes it |
| `/list name` | Shows it |
| `/set`, `/let`, `/unset` | Variables |
| `/if (...) ... %; /else ... %; /endif` | Decides |
| `/while (...) ... %; /done` | Repeats while true |
| `/for i 1 5 command` | Repeats with `i` from 1 to 5 |
| `/return`, `/break`, `/shift` | Give back a value, leave a loop, drop the first word |
| `/play page.wav` | Plays a [sound](help.md#sounds); `/play -s` stops |
| `/echo`, `/send` | Show to you, send to the world |
| `/substitute` | Replaces the line that set off a trigger |
| `/eval` | Runs a line with substitutions |
| `/test` | Works out an expression |
| `/repeat`, `/ps`, `/kill` | Timers |
| `/quote` | Sends or shows the lines of a file |
| `/load`, `/log`, `/recall` | Run a file, keep a log, show old lines |
| `/addworld`, `/connect`, `/dc` | Worlds |
| `/trigger -n` | Tests triggers |
| `/help topic` | tf's reference |

The scripts that come with tf are good to learn from. They are in its
`tf-lib` folder, each with a comment at the top saying what it does.
