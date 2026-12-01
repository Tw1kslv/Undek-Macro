# The `.undek` language

This is the reference for what a `.undek` script can contain. If something here
and the code disagree, the code is right and this page is a bug worth fixing.

## Shape of a script

A script is a list of statements. Whitespace and `//` comments are ignored, a
newline means nothing, and braces group statements into blocks. There are no
semicolons.

```text
// hold 4, then right click
KeyDown("4")
Wait(15ms, humanize=true)
KeyUp("4")
Wait(20ms, humanize=true)
MouseDown("right")
Wait(25ms)
MouseUp("right")
```

Filenames end in `.undek` by convention. `include "other.undek"` pastes another
file in place, up to eight levels deep.

## Values

There are two kinds of value, and they don't mix implicitly:

- **Numbers** — doubles. `100`, `0.02`, `-3`. Time arguments may carry an `ms`
  suffix (`Wait(15ms)`); a bare number for a time is milliseconds.
- **Points** — a pair of numbers, written `Point(x, y)`. A point can be stored
  in a variable and passed to `Click` or `MoveTo`.
- **Strings** — in double quotes. `\"` and `\\` are decoded; every other
  backslash is kept as typed, so `"C:\temp\ui.bmp"` means the Windows path.

Booleans are their own small pair of keywords, `true` and `false`, and only
appear as the value of `humanize`.

`humanize=false` is the "just do it" setting: exact timing, a straight move, no
aiming spread inside `radius`/`box_w`/`box_h`, and none of the profile's
occasional cursor noise. It exists so a macro that has to hit a particular pixel
isn't quietly fighting your own humanization settings.

## Variables

```text
var target = Point(500, 300)
var distance = 40
var scaled = distance * 2 + 5
var hits = 0
hits = hits + 1
var spot = FindImage("button.bmp", tolerance=10)
var second = FindImage("row.bmp", tolerance=10, index=2)
var red = FindColor(0xFF0000, region=Rect(0, 0, 640, 480))
var nearest = FindColorSpiral(0x00FF00, from=Point(400, 300))
Click(target)
Click(spot)
```

- `var name = Point(...)` creates a point variable.
- `var name = <expression>` creates a number variable.
- `name = <expression>` gives an existing variable a new value. A point
  variable takes `Point(...)` or another point variable, so a target found
  earlier can be kept under a second name. The name has to exist already:
  assigning to one that was never declared is refused, because a typo would
  otherwise make a second variable that nothing ever reads.
- `var name = CountImage("row.bmp", tolerance=, region=, scale=, ignore=)`
  creates a number variable holding how many copies of the picture are on
  screen. It takes the same arguments as `ImageExists` and no `index`. Finding
  none is the answer `0` rather than a stopped run, which is what a script
  watching a list needs. A copy is the whole rectangle it was found at, so a
  region whose rows repeat counts once rather than once per row.
- `var name = FindImage(...)` creates a point from a picture on screen. It
  takes the same `tolerance`, `region`, `scale` and `ignore` as `ImageExists`,
  plus `index=<n>`, which returns the nth copy of the picture in reading order
  (counted once per copy, so neither a pixel along it nor a row of it counts
  again) so a list of identical rows can be walked. Asking for a copy that isn't
  there stops the run and says how many were found.
- `var name = FindColor(0xRRGGBB, tolerance=<0-255>, region=Rect(...))` creates
  a point from the first pixel of that colour on screen, in reading order.
- `var name = FindColorSpiral(0xRRGGBB, from=Point(x, y), tolerance=<0-255>,
  region=Rect(...))` creates a point from the match nearest `from`. `from` is
  required: a spiral that starts at (0, 0) is a guess, not a search. It scans
  the whole region and keeps the nearest hit, so the answer doesn't depend on
  the order pixels are visited in.

Both colour finds stop the run with `FindColor: not on screen` when nothing
matches, the same way `FindImage` does, because a macro that clicks a guess is
worse than one that says what it couldn't find.
- Reading a variable that was never set is a runtime error, not zero.

## Expressions

Numbers support `+ - * /`, unary minus, brackets, literals and number
variables. Precedence is the usual one: unary minus binds tightest, then `*`
and `/`, then `+` and `-`. Division by zero is an error. Expressions can be
used anywhere a number is expected: `Wait(base * 2)`, `loop 3 + 1`,
`Scroll(-amount)`, `Point(x + 10, y)`.

## Statements

| Statement | What it does |
|---|---|
| `profile default_sigma=<ms>` | Sets the timing spread for this script. Any other setting name is an error. |
| `var ...` | Creates a variable (see above). |
| `name = <expr>` | Changes an existing number or point variable. |
| `Wait(<expr>, humanize=true\|false)` | Waits, humanized unless told otherwise. |
| `RandomWait(<min>, <max>)` | Waits a uniformly random time in the range. |
| `MoveTo(<point>, humanize=...)` | Moves the cursor. |
| `Click(<point>, humanize=..., radius=, box_w=, box_h=)` | Moves and left-clicks, optionally at a random offset inside a disc or box. |
| `KeyDown("k")` / `KeyUp("k")` | Presses or releases one key. |
| `PressKey("k", hold_min=, hold_max=, humanize=)` | Press and release with a hold. |
| `MouseDown("b")` / `MouseUp("b")` | Holds or releases `left`, `right`, `middle`, `x1`, `x2`. |
| `Scroll(<expr>)` | Turns the wheel; negative is down. |
| `loop <expr> { ... }` | Runs the block a fixed number of times. |
| `while [not] <condition> { ... }` | Repeats while a condition holds. |
| `repeat_until [not] <condition> { ... }` | Runs once, then until a condition holds. |
| `WaitUntil(<condition>, timeout=<ms>)` | Polls a condition until it's true or the timeout expires. |
| `break` | Leaves the innermost loop. |
| `Log("message", <value>...)` | Writes to the Execution Log and `logs/`. |
| `include "file.undek"` | Pastes another script in place. |
| `Call("Name", <args>...)` | Runs a function registered from C++, including one a plugin added. |
| `if [not] <condition> { ... } [else { ... }]` | Branches. |

`Log` joins everything after its first string with a space, so one line can
report what was found: `Log("spot", spot, "count", n)` writes
`[log] spot (412, 260) count 3`. A number expression prints as a number and a
point variable prints as `(x, y)`, which saves building the sentence in pieces.

## Conditions

`if`, `while`, `repeat_until` and `WaitUntil` take the same condition forms:

- `WindowTitle("text")` — the active window's title contains the text.
- `PixelAt(x, y) == 0xRRGGBB [tolerance <0-255>]` — a screen pixel matches a
  colour. The `==` and the colour are required, and an unreadable pixel never
  matches.
- `ColorExists(0xRRGGBB, tolerance=<0-255>, region=Rect(x, y, width, height))`
  — a colour is somewhere in the region, or on the whole screen when no region
  is given. This is the one to use when the pixel that matters isn't at a fixed
  coordinate, and it is what `FindColor` and `FindColorSpiral` are built on.
- `ImageExists("file", tolerance=<0-255>, region=Rect(x, y, width,
  height), scale=<25-400>, scale_span=<0-100>, ignore=0xRRGGBB)` — a picture is somewhere on
  screen. The file is a BMP, PNG or JPEG, decided by its bytes rather than by
  its extension, and a PNG with transparency is compared by its colour channels
  alone. Exact pixels unless a tolerance is given. A region limits the search
  to that rectangle in desktop coordinates, which is both faster and how you
  tell two identical icons apart. `scale` resamples the template before
  comparing, so a picture cropped at 100% still matches where the display draws
  it at 125%. `scale_span` walks outwards from `scale` in steps of 2 up to that
  many percent either way, so `scale=125, scale_span=10` covers 115 to 135 and
  the percentage doesn't have to be guessed exactly. `ignore` names a colour that means "whatever is here": every
  template pixel of exactly that colour is skipped, so a crop whose background
  you flood filled with it matches over an animation. When a search finds
  nothing the log says where it got closest and the tolerance that spot would
  have needed, which is the number to raise `tolerance` to.
  A relative picture path is looked for as written, then beside the script, then
  in the app folder — the same three places `undek check` looks, so a picture it
  accepts is one a run will load.

`not` in front of a condition flips it.

## Errors

A script is parsed completely before anything runs, so a broken script does
nothing at all. Errors carry `line N, column M:` and the parser reports as many
as it can find in one pass rather than stopping at the first.

Argument mistakes are parse errors: an unknown name (`radious=4`), a
non-boolean `humanize`, a negative size or hold, a hold above 600000 ms, or a
`hold_max` below `hold_min`. Being strict is deliberate: a silently ignored
argument looks like a working script that behaves oddly.

Runtime failures (an unsupported key, a missing template, a lost window) are
reported in the Execution Log and, where continuing makes no sense, stop the
run with the reason. Stopping the macro always releases held keys and buttons,
including one whose release during a click never confirmed.

Keys and mouse buttons are held by claim rather than by a single owner. When
two statements want the same key or button down, it stays down until the last
of them lets go: a `PressKey` inside a `KeyDown` hold leaves that hold alone,
and a `KeyUp` or `MouseUp` with another hold still open says so in the log
instead of releasing it. A `Click` is a whole press and release of its own, so
while the left button is held it is skipped and the log says why rather than
ending the hold.

The 600000 ms hold limit is the ceiling after humanization too: a profile can
stretch a hold, but never past it.

## Limits

The profile caps how much a script is allowed to do: `max_loop_iterations`,
`max_total_instructions` and `max_runtime_sec` (0 means no cap). Waits,
humanized paths and image searches check the runtime cap while they run, not
only between statements, so a runaway script stops quickly.

A `loop` count is clamped to plus or minus a billion before the iteration cap
is applied, so a count written past that is capped like any other scale of
script and never wraps around. A count of zero or less runs the block zero
times.

A single `Wait` is held to 86400000 ms (a day) by the parser and by the
runtime, and a `RandomWait` past it is refused when it is about to sleep. A
duration that large is a mistake in the script, so it is reported instead of
slept.

## Stability

The syntax has been stable since 0.10 (expressions) and 0.25 (argument
validation). New statements and arguments are additive; when a script written
for an older version no longer parses, that's a regression. There is no version
header in a script file, so avoid relying on anything documented here as
"probably fine" — if it isn't on this page, treat it as internal.
