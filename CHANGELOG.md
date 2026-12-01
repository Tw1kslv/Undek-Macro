# Changelog

Version numbers follow the usual `major.minor.patch` reading: patch releases fix
things, minor releases add things, and 1.0 is the first release I'm willing to
call finished.

## 1.33.1

- **A repeated picture counts once.** `CountImage` and `FindImage(index=)` stepped
  over a copy to the right but not downwards, so a template whose rows repeat
  matched again one row lower over the region it already covered. One icon could
  be counted once per row of itself, and a request for the second copy could
  come back with the same object twice. A copy is a rectangle now: when one is
  accepted, every origin inside it is skipped, and copies that merely touch are
  still separate. A picture with repeating rows also stops being examined again
  at every row of itself, so counting one costs less than it did.
- **An autosave comes back only when it is newer.** The editor restored any
  `.autosave` that differed from the file, so a copy left behind by an older
  session could replace text that had been saved since. It compares the two
  timestamps now and leaves an older autosave alone. An empty autosave used to
  be ignored, which made a script cleared to nothing the one edit that could not
  come back, and it counts like any other now. Only a read that actually happened
  counts, too: `readFile` answered an empty string for a file it could not open,
  so a locked or unreadable autosave came back as an edit that cleared the
  script. It reports whether the read happened now, and the recovery uses only
  the answer that did. The read itself is unchanged: it is still text mode, so a
  script written with CRLF line endings still reads back with LF, which is what
  the parser, the CLI and the editor already saw. The autosave write goes through
  a temp file and a replace, so a crash mid write can no longer leave a cut off
  autosave that reads as an empty script. The "Recovered unsaved changes" notice
  also shows now: the "Loaded <path>" line that follows it used to overwrite it
  in the same call.
- **A huge picture is refused before it is decoded.** `decodeImage` checked the
  size only after `stbi_load_from_memory`, which allocates and decompresses the
  whole image first, so the 64 million pixel limit arrived too late to save the
  memory it exists for. The dimensions are read from the header with
  `stbi_info_from_memory` first, the size is checked there, and the check after
  the load stays as a second line. A PNG or JPEG whose header declares more than
  the app takes is refused without a decoded buffer existing at all.
- **The registry copies what it hands out.** `FunctionRegistry::find()` and
  `info()` returned pointers into the registry's own vector and released the
  mutex on the way out, so a later `add()` could reallocate the storage and a
  `remove()` could erase the entry a caller still held. Both are gone: `findPlain()`
  copies the function out under the lock, the way `findInfo()` already copied the
  declaration, and nothing public hands out a pointer into the registry now.
- **A plugin's declaration is checked as written.** `add_function` accepted a
  positive argument count with a null array and read straight through it, which
  was a crash during registration rather than an error a plugin could see. That
  is refused now. A plugin that declares zero arguments also means exactly zero:
  the declaration used to read as the unconstrained shape an old C++ registration
  gets by saying nothing, so the guide's promise that the declared shape is
  checked did not hold for it. C++ registrations that say nothing are unchanged.
- **The delete prompt matches what delete does.** It still said the macro could
  not be undone, which stopped being true when File > Undo delete arrived. It now
  says the most recent delete can be put back there, which is the limit of the
  single copy the list keeps.

## 1.33.0

- **Injected events carry the extra info a device leaves.** `SendInput` writes
  zero into `dwExtraInfo`. Every mouse event now carries
  `0xFF515700`, the value a hardware mouse leaves, and every key event carries
  its scan code in the high word the way a real keyboard does. The two event
  batch in `clickLeft` and its release retry stamp themselves as well, since
  they go straight to `SendInput` and never pass through `sendOne`. This is not
  the injected flag: `LLMHF_INJECTED` still marks the packet, and only a sender
  below user mode clears it.
- **Delays no longer read as a loop.** The minimum inter-packet delay was drawn
  uniformly from 15 to 20 ms, so every gap sat the same distance from the last
  one, which is the shape a loop produces. It is now drawn from a Beta(2, 5)
  over the same bounds: 15 ms stays the floor, 20 ms stays the ceiling, and
  most of the mass sits near the floor with a tail toward the top, which is how
  human gaps fall.
- **Path steps drift.** A generated path hands out one delay per step, so a
  whole move put its packets on an interval flat to the millisecond, and the
  fine timer held for the length of a move made it flat to a few microseconds.
  `moveAlongPath` scales each step by 0.82 to 1.22, which keeps the curve and
  the arrival point and scatters the gaps the way a mouse polling off a fixed
  rate does. A move now lands a few percent longer or shorter than it planned.
- **A click holds the button.** A humanized click sent its press and its release
  in one batch, so the two events carried the same timestamp and the button was
  down for zero milliseconds, which is a shape no hand makes. The click now
  presses, holds, and releases, with the same retry on a release that doesn't
  confirm. The hold is `click_hold_min_ms` and `click_hold_max_ms` in the
  profile (35 and 110 by default, two sliders in Settings) and goes through the
  profile's own hold sampling.
- **The editor can find and replace.** There was no search at all, so a 500
  line script was navigated by scrolling. Ctrl+F opens a row under the toolbar:
  a search box, Next and Prev (F3 and Shift+F3), a case switch, a replacement
  box, Replace and All. A hit is selected in the field and scrolled into view,
  wrapping at the end, and a replace is one step in the undo history.
- **An unsaved script survives a crash.** The editor writes the text it already
  autosaves a `.autosave` file beside the macro every five seconds while it is
  dirty, and the next open offers it if it is newer than what is on disk. Saving
  deletes it, so a clean file never carries a stale copy.
- **A batch run.** File > Run a set of macros ticks macros in a list and runs
  them one after another on one worker, logging each start and which ones
  failed, instead of starting each by hand.
- **A delete can be taken back.** The macro list keeps the text of the last
  deleted file, and File > Undo delete writes it back. A stray click on a small
  row no longer costs the macro.
- **The path preview shows speed.** The plot drew the curve and the handles but
  not how fast each step goes, so the jerk, ease and asymmetric settings were
  invisible until a run. A bar per step under the curve is that speed, and the
  curve sliders no longer need a run to compare.
- **The debugger lists numbers.** The panel showed point variables only, so a
  counter could be watched through `Log` and nothing else. Both kinds are
  listed now.
- **A move keeps its fraction.** Each relative step was rounded to whole pixels
  and dropped when both deltas came out zero, so a slow move sent nothing at
  all and slid off the curve it planned. The leftover is carried into the next
  step.
- **One timer tick for the whole run.** The 1 ms timer was held only while a
  move ran, so a `Wait` between two moves was anywhere from the number asked to
  15 ms longer, and the gap between packets switched shape halfway through a
  macro. The run holds it from start to finish.
- **A picture can be found without guessing the scale.** `scale_span=` walks
  outwards from `scale` in steps of 2, so a display at 125% or 150% no longer
  needs the exact percentage typed into the script. `CountImage` ignores the
  span, because a copy has only one size.
- **Interception moves on every monitor.** Its normalised range covers the
  primary screen only, so a move to a second monitor fell back to a `SendInput`
  absolute packet. It goes out relative through the same device now.
- **The test for the backend fallback runs in a sandbox.** A machine with the
  Interception driver installed had its `interception.dll` in the build folder,
  so the check that `auto` falls back found a driver and failed for the wrong
  reason. The test binary is copied into its own folder and run from there.
- **The window stopped naming the build.** The title carried the version number,
  and the window class, the grab overlay's class and the single instance mutex
  were the product name in plain text, which is a fingerprint on any machine
  that looks. The titles read `Undek Macro` and the classes are generic, so the
  running version no longer announces itself outside the About box.

## 1.32.0

- **Ctrl+Z works in the script editor.** The text field had the small undo a
  text box keeps, which only reached back to the moment it was clicked into,
  and the builder, the recorder and Grab picture wrote into the script with no
  way back at all. The editor keeps its own history now: Ctrl+Z and Ctrl+Y,
  plus Undo and Redo at the top of the Edit menu, step through every change the
  script has had, typed, pasted, built, recorded or grabbed. A burst of typing
  is one step, so undo gives back what was typed rather than one letter, and a
  pause ends the burst. Undoing back onto the saved file clears the unsaved
  marker and the save prompt with it.
- **A parse error can be jumped to.** A check or a failed run marks its line in
  red but left the caret wherever it was, so a long script still had to be
  scrolled to find it. While there is an error line the toolbar grows a `Go to
  line N` button, and it puts the caret at the start of that line and scrolls
  the code view to it.

## 1.31.0

- **A variable can be changed.** `var` was the only way to give a name a value,
  so a counter or a running total inside a loop needed a new name every time.
  `x = x + 1` now updates a variable that already exists, a point variable
  takes `Point(...)` or another point variable, and a name can change from a
  point to a number. Assigning to a name that was never declared is refused,
  because a typo used to have nowhere to go and a silently created variable is
  worse than an error. Declaring or assigning a name also clears the other
  kind, which closes an old gap where `var p = Point(1, 2)` followed by
  `var p = 5` left the point behind for `MoveTo(p)`.
- **A repeated picture can be counted.** `FindImage(..., index=)` could ask for
  the third copy of a picture and stop the run when there were only two, which
  is right for clicking and useless for watching.
  `var n = CountImage("row.bmp", tolerance=, region=, scale=, ignore=)` answers
  how many copies are on screen, and zero is the answer rather than a stopped
  run. The scan steps over each copy, so a row of identical slots counts once
  per slot instead of once per pixel along it. `CountImage` takes no `index`, since the
  count is the whole answer.
- **`Log` can print a value.** It took a literal string, so a run could not say
  which spot it found or how many there were. `Log("spot", spot, "count", n)`
  writes the message and each value after it, joined with a space, with a point
  variable printed as `(x, y)` and an expression printed as its number.

## 1.30.0

- **A grabbed picture can be a PNG or a JPEG.** Grab picture wrote a `.bmp`
  because that was the only format the project could write itself, which is the
  largest of the three for the same pixels and not what a screenshot tool hands
  you when you already have the crop. `saveImage` in `src/vision/Image.cpp` now
  picks the format from the extension, PNG and JPEG go through the vendored
  `stb_image_write.h`, and the box above the button picks which one the next
  grab writes. A JPEG goes out at quality 90, which is close enough that a
  template still matches. The line added to the script names the file that was
  actually saved.
- **The grab has a hotkey.** `Ctrl + Shift + G` starts it from anywhere, whether
  the editor has focus, is behind another window or is in the tray, so a picture
  can be taken without digging the sidebar out first. It can be changed in
  Settings beside the picker, and the arming press is still ignored so the key
  that started the grab can't become the first corner.
- **The grab is one drag and shows what it is about to take.** Two blind clicks
  used to be the whole of it: the rectangle existed in the pointer's head until
  the picture was already saved and named, and a click that never moved still
  wrote a template. It is one drag now: press the left button, the box grows
  with the pointer, and letting go takes the shot, so the frame that was on
  screen is exactly the picture that lands on disk. A press that never becomes
  a box leaves the grab armed instead of saving a line. `src/editor/GrabOverlay.cpp`
  draws that frame, a click through popup with the file name and the live size
  written inside it, so the name, the format and the size are all visible
  before the shot. It never takes focus, and it declares itself excluded from
  screen capture with `SetWindowDisplayAffinity(WDA_EXCLUDEFROMCAPTURE)`.
- **The grab freezes the screen, and a grabbed picture keeps its colours.** The
  desktop is copied once when the grab starts and that copy is what goes back on
  screen, over every monitor and dimmed, with the box being dragged left at full
  brightness, so nothing can move under the box and the picture is cut from the
  pixels that were framed. `src/editor/GrabOverlay.cpp` is that frozen desktop
  rather than a frame over a live screen, the picture comes out of it through
  `cropFrame` instead of a second `BitBlt`, and `ScreenGrab` stopped swapping red
  and blue on the way out of a capture: a 32-bit DIB already reads `0xRRGGBB`,
  and the extra swap had been turning every blue and purple window red in all
  three formats. A box that is one flat colour is saved like any other, since a
  solid button is a real picture: only a click that never became a box is
  refused now.
- **A picture can be asked for at another size.** A template cropped at 100%
  stopped matching the moment Windows or a game drew it at 125%, and the only
  cure was cropping it again on that machine. `scale=125` resamples the template
  before the search, from 25% to 400%, and the match comes back at the size it
  was actually found, so a scaled `FindImage` still points at the middle of the
  button.
- **Part of a template can be a don't care.** A crop with an animated counter, a
  cursor or a tooltip over it used to need one template per frame. `ignore=<colour>`
  names a colour that stands for "whatever is here": every template pixel of
  exactly that colour is skipped, and those pixels can't be picked as the anchor
  a search starts from either. `0xFF00FF` is what a flood fill leaves behind in
  Paint, which is the quickest way to mask a picture by hand.
- **A repeated picture can be counted.** `FindImage("slot.bmp", index=2)`
  returns the second copy in reading order. Copies are counted once each rather
  than once per pixel along the same picture, so a list of identical rows can be
  walked. Asking for a copy that isn't there stops the run with how many were
  found instead of "not on screen".
- **A miss says what it was close to.** "not on screen" left the user guessing
  between a picture that moved and a tolerance that is too tight. The search now
  keeps the position that got furthest into the template and does one full
  compare there, so the log reads "closest was at (412, 260) and needs tolerance
  37". That number is the tolerance to use, and it costs one compare per miss.
- **The sidebar can grab a template.** Grab picture takes two clicks on screen,
  crops what is between them, and saves it as a `.bmp` beside the open macro,
  with the `ImageExists` line for it added to the script and the clipboard.
  Cropping a picture for a script used to mean Paint, a careful crop, and
  remembering where the file went.
- **A picture search starts from its most telling pixel.** Every position used
  to be tested at the template's top left corner first, and on a crop whose
  corner is the flat colour of the window behind it, almost every position on a
  4K desktop passed that test and then paid for a row or two of pixels before
  being rejected. The search picks up to three pixels that stand out from their
  neighbours now and tests those first, so a position that isn't the picture
  costs a handful of comparisons. What matches hasn't changed, only how quickly
  a miss is ruled out.
- **The last two windows can't be collapsed either.** Recorded actions and the
  Visual builder still folded down to their title bars on a stray double click,
  which the settings, hotkey and debugger windows stopped doing in 1.25.0.
- **The welcome panel fits its own content.** It opened at a fixed 540 by 400,
  which is shorter than the text plus the list of things the first start
  created, so the Got it button sat below the bottom edge until you dragged the
  window taller. The height follows the content now and the width stays at 540,
  so the panel arrives whole and reads to the end.
- **A selected macro is easier to find.** The highlight only covered the text
  line, so it sat as a thin band at the bottom of a row whose checkbox was
  taller than it. Every row is a frame high now and the label is centred in it,
  so the highlight is no taller than the checkbox beside it.
- **A grab waits for the second click.** The two click grab finished on the
  frame after the first corner, because the button that set the corner was
  still held and the poll read that as another click. A normal click lasts
  three to eight frames, so the grab usually ended as "too small to be a
  picture". It acts on a press that starts after the previous one now, the same
  edge the mouse hotkeys use, and it can no longer land on an existing picture
  when a folder already holds every suffix of the name.
- **A region search only copies the region.** `region=Rect(...)` saved the scan
  but not the capture, so a check on a 4K desktop still copied all eight
  million pixels before looking at a small part of them. The capture is the
  rectangle now, clamped to the desktop, and two checks share one capture only
  while they ask for the same rectangle.
- **One bad binding no longer turns off every hotkey.** A hotkey that doesn't
  parse stopped registration before the rest of the set was tried, so a typo in
  the bindings file left macros off. The entry is named in the status line and
  skipped, and the other bindings still register.
- **Closing with unsaved changes asks first.** Closing the window with close to
  tray off, quitting from the tray, and File > Exit all dropped an edited
  script without a word, while switching macros already asked. All three ask
  now: save, discard, or stay.
- **Window titles are read as Unicode.** `require_window`, `WindowTitle(...)`
  and the per window profile rules went through the ANSI call, so a title
  outside the active code page came back as question marks and matched nothing.
  The title is read wide and handed to the rest as UTF 8.
- **An error inside an include names the include.** A parse error in an
  included file showed line numbers that read like the parent's, with no hint
  of which file they were in. Errors carry `(in <path>)` now, and a missing
  include and one that nests too deep report a line like every other parse
  error.
- **The builder can write a picture check.** It could wrap steps in a window or
  a pixel check but had no picture check at all, so `scale=` and `ignore=` were
  only reachable by typing them. A picture row takes the name, tolerance, scale
  and ignore colour, and the wrapped block writes the same arguments
  `ImageExists` takes.
- **A colour can be found without knowing where it is.** `PixelAt` needs a
  coordinate, which is useless for a health bar, a highlight or a rare drop that
  can be anywhere on a 1440p desktop. `ColorExists(0xRRGGBB, tolerance=,
  region=)` answers yes or no over the whole screen or a rectangle, and
  `var p = FindColor(...)` returns the first match so it can be clicked.
  `FindColorSpiral(..., from=Point(x, y))` returns the match nearest a point,
  which is the one that matters on a minimap or a list. A colour find that
  comes back empty stops the run and says so instead of clicking (0, 0).
- **Templates can be PNG or JPEG.** A picture had to be an uncompressed BMP, so
  every screenshot had to be converted before a script could use it, and a
  screenshot tool set to PNG produced `invalid image`. The reader looks at the
  bytes instead of the extension and takes BMP, PNG or JPEG, with the same size
  limits as before. Transparency is compared by colour channel alone, since a
  screen has nothing to blend a PNG's alpha with. The decoder is vendored
  `stb_image.h` with only those two formats compiled in, so there is still no
  runtime dependency and the BMP reader, and its fuzz corpus, is unchanged.
- **The mouse has a speed curve setting.** The path was always the minimum jerk
  curve, with the step count tied to the duration at a fixed four milliseconds
  and a Fitts term that assumed every target was twenty pixels wide. The
  Movement section now has a speed curve (minimum jerk, ease in out or
  asymmetric), the target width the timing assumes, the sampling interval and
  how many points the settle after an overshoot takes. A `Click` with a `radius`
  passes that radius in as the target width, so a wide button is reached sooner
  than a single pixel, which is what Fitts' law says should happen. All four are
  in the profile file, validated, and have tests.
- **Functions can come from a plugin.** `FunctionRegistry` was built for
  extensions, with declared arguments, a return type and a version, but nothing
  could add to it except the build itself. A library in the `plugins` folder
  beside `undek.exe` is loaded on start and calls `undek_plugin_register` with a
  plain C struct, so it can be built with another compiler. What it registers
  shows up in `Call` and in `undek check`, and a declaration that doesn't fit a
  call is still refused before the plugin sees it. First start creates the
  folder, the zip ships it and the installer makes it, so a library has
  somewhere to go without the user making the folder by hand. The loader test
  builds a real library and loads it, so the ABI is exercised rather than
  described.
- **The README says why it is different before it says how to install.** The
  top of the page is now the comparison people ask for (size, RAM, no runtime,
  driver level input, the IDE parts), a ten line script that waits for a picture
  and clicks it, and a row of screenshots. `docs/media/README.md` lists the
  shots to take and what each one should show, so the page fills in as they
  land. The function list at the bottom is a pointer at `docs/language.md` now
  instead of a second copy that could drift from it, and
  `examples/showcase_all_features.undek` is named beside the short script at the
  top rather than in a section of its own.
- **The delete prompt holds its centre.** The panel took its width from the
  sentence in it, and the sentence carries the macro name, so a long name made a
  dialog wider than the app. A window wider than the viewport is clamped against
  one edge rather than centred, which is why it looked off centre and why its two
  buttons sat hard left inside all that width. The width is held at about 22
  times the font size now, the sentence wraps inside it, the buttons centre on
  their line, and the height still follows the content so the panel never opens
  with a button below its own edge.

- **A humanized move keeps a fine clock.** Windows rounds `Sleep` up to its 15.6
  ms timer tick unless the process asks for a finer one, while the path sampler
  leaves a step about every four. Each step therefore landed in fifteen, which
  turned a half second move into two and a half and moved the cursor in visible
  jumps. `ActionScheduler::moveAlongPath` asks for a 1 ms tick for the length of
  one move and hands it back afterwards.
- **The curve handles in the path preview can be dragged.** The plot drew the two
  control points and left them where the random curve had put them. It is one
  invisible button over the plot now: a press within seven pixels of a handle
  grabs it, the handle follows the pointer at the scale the plot had when it was
  grabbed, and `PathGenerator::generatePath` takes the handles as `fixed_c1` and
  `fixed_c2`, so the curve that is drawn is the curve a run would take. `Regen`,
  `Use profile`, `Reset`, the start and target fields and the curve slider give
  the sliders back.
- **The aim trainer example aims like the round is scored.**
  `examples/aim_trainer.undek` clicks inside the ring (`radius=7`) instead of on
  the middle pixel, waits for the target it just hit to leave the screen instead
  of a fixed humanized pause, and puts no humanized wait between the click and
  the search for the next target, so the flight is planned for the whole ring and
  the next search starts as soon as the old target is gone.

## 1.29.0

- **The window draws its own title bar.** The editor is frameless now: no system
  caption, and the name, the drag area and the minimize, maximize and close
  buttons are drawn in ImGui along the top of the menu bar. A drag hands the
  move to Windows, so snapping, double-click to maximize and the drop shadow
  still work, and a drag started straight after the previous one is picked up
  as readily as the first. The window keeps its taskbar button, maximizing
  stops at the work area instead of covering the taskbar, and the corners are
  rounded while it isn't maximized, without moving its bounds. The three
  buttons act when they are released, like the system's own. Minimize follows
  the minimize to tray setting and otherwise leaves the window minimized on the
  taskbar, and close follows close to tray.
- **The macro list lines up.** A macro with a binding sat in a taller row than
  one without, and its name started a few pixels further right, because the
  checkbox is a whole frame high and the empty space left where one would be
  was neither as wide nor as tall. Every row now reserves that frame height, so
  the names share one left edge and the rows are evenly spaced.
- **The builder's loop count is readable.** The number sat in whatever width
  the two step buttons left over, which was barely wider than the digit itself,
  so it looked clipped and pushed to one side. It has a box of its own now, the
  value sits in the middle of it, and the box widens with the digits instead of
  cutting them off.
- **A window's title bar can be seen.** The bar of the settings, hotkey,
  debugger and builder windows was the same shade as the panel under it, so the
  bar you drag or close them by disappeared into the window. It has a colour of
  its own now, brighter again while that window has focus.

## 1.28.2

- **An include is looked for beside the script.** `include "shared.undek"` only
  searched the working folder and the app folder, so a file kept next to the
  macro failed to load even though a picture beside it was found. The parser now
  takes the script's folder, tries that first, and a nested include looks beside
  the file it came from.
- **A hotkey run finds the macro's own folder.** Starting a binding never passed
  the script's folder to the runner, so `ImageExists("btn.bmp")` worked from the
  editor and reported "not on screen" from a hotkey. Both paths pass it now.
- **A `PixelAt` colour can't be cast out of range.** `PixelAt(0, 0) == 1e300`
  converted a double an `unsigned int` can't hold, which is undefined behaviour
  from a line of script. A colour outside `0x000000` to `0xFFFFFF` is refused
  where it is parsed, the same way the other limits are.

## 1.28.1

- **A wait can't be infinite.** A seconds value large enough that multiplying
  it by 1000 overflowed was accepted and stored as an infinite duration, and
  the sleep loop then subtracted 25 ms from infinity without ever making
  progress, so the run sat there until Stop. The lexer turns such a number away
  now, a literal `Wait` is held to 86400000 ms (a day), and the sleep itself
  refuses anything past that, which also catches a duration computed from an
  expression or a `RandomWait`.
- **The editor checks a profile before it uses it.** Loading a profile ignored
  both the load result and `validate()`, so a hand edited file with an inverted
  range reached the preview path generator. Loading now goes into a copy and is
  only applied when it validates, with the reason in the status bar. Saving
  checks the same thing, so a profile the runtime would refuse can't be written
  out.
- **A `while` counter can't overflow at the cap.** The counter was incremented
  before it was compared, so a `max_loop_iterations` of `INT_MAX` overflowed it
  on the way past the cap. It is compared first now.

## 1.28.0

- **A loop count can't narrow into a negative one.** A literal past `INT_MAX`
  was converted to `int` before the iteration cap was applied, so
  `loop 2147483648` became a huge negative count and ran zero times. Literals
  and expressions now share one limit, so both are clamped the same way and the
  cap is what decides how often the loop runs.
- **Profile numbers are checked before they are converted.** Integer settings
  such as `steps_per_100px` or `max_loop_iterations` went through `get<int>()`,
  which truncates a fractional value and wraps one too large for an `int`. A
  profile with either is rejected as a whole now, and the profile in use is left
  alone.
- **A pause can't outlive its run.** Pressing pause in the moment between a run
  ending and the editor noticing could set the flag just after cleanup had
  cleared it, so the next run started paused. Pause requests now go through the
  run slot under the same lock as the end of a run, and a late one is refused.
- **The ImGui download is hash checked.** The archive was pinned to a tag but
  not to its contents, unlike the JSON header. It has the same SHA256 check
  now.

## 1.27.0

- **Cleanup releases each held input once.** A key or button can be both
  confirmed held and possibly held, and the two lists were released one after
  the other, so the same physical input got two releases. Cleanup now releases
  the union of both lists, which can't eat a real press in whatever comes next.
- **A failed `PressKey` can't release another statement's hold.** The press
  that never confirmed still ran the release bookkeeping, so with the failure
  policy on continue it could end a `KeyDown` hold and drop its claim. It only
  compensates for a press of its own now, and leaves a key another statement
  already holds alone.
- **A `Click` waits while the left button is held.** A click is a press and a
  release of its own, and the release used to end a `MouseDown` hold that still
  owned the button. Such a click is skipped and the log says why, for humanized
  and plain clicks alike.
- **The recorder distance check can't overflow.** The gap between two moves was
  squared in `long long`, which the full coordinate range overflows. It is
  measured with `std::hypot` now.
- **Humanization can't stretch a hold past the limit.** `hold_scale_max` and
  `hold_panic_mult_max` had no upper bound, so a profile edited by hand could
  turn an accepted hold into days. Both are capped at 10, and the sampled hold
  is clamped to the 600000 ms limit after scaling.
- **Visual builder improvements.** The deletion prompt is centred. `Use cursor`
  waits for a click on the spot you want instead of taking the button's own
  coordinates. The pixel check has a `Pick` button that fills in the position
  and colour in one click. The three wrap buttons line up in one column,
  `Insert into script` is coloured like the other main actions, steps can be
  moved up and down, and `Top level` is disabled at the top and highlighted
  when steps are going into a block.

## 1.26.0

- **A click that couldn't let go is cleaned up.** The click paths retried a
  release that failed, but when both releases lost, the button was reported as
  failed and forgotten. Cleanup only knows about buttons the script asked for,
  so a left button left down stayed down. A failure now says whether the press
  might still be held, and such a button goes on the cleanup list before the
  run stops.
- **More than one statement can hold the same key.** `KeyDown("w")` followed
  by `PressKey("w", ...)` ended with the press releasing the key, so the hold
  `KeyDown` asked for was gone for the rest of the script. Two `KeyDown`s with
  one `KeyUp` between them had the same problem, and mouse buttons worked the
  same way. Every press and hold now claims the key or button, it stays down
  while any claim is left, and only the last one sends the release. A `KeyUp`
  or `MouseUp` that leaves another claim open says so in the log.
- **Holds have a top end.** A press could ask for `hold_min=1e300`, which
  reached the scheduler's clock conversion and wrapped. Holds are now refused
  above 600000 ms, and the scheduler cuts any wait past 1e9 ms and ignores a
  value that isn't a number, so a runtime limit isn't the only thing keeping
  the conversion in range.
- **The recorder's move spacing can't overflow.** The distance between two
  moves was squared in an `int`, which a long jump could overflow and turn into
  a small number. It is worked out in `long long` now.
- **The `FunctionRegistry` rules mention threads.** The comment said lookups
  are locked; it now also says a copy outlives a removal on another thread and
  that no lookup sees half an entry.

## 1.25.0

- **A refused `PressKey` is let go of once.** When the desktop turned the
  press down, the release after it was never reported back, so the key stayed
  on the list of things cleanup releases. The run ended with an extra release
  for a key that was already up, which can eat a real press of that key in
  whatever comes next. A release that works now takes the key off the list
  straight away.
- **`undek --version > NUL` keeps quiet.** The app looked for a console by
  file type alone, and NUL is a character device like a console is, so it
  opened one and printed there. It asks `GetConsoleMode` now, which only a real
  console answers, so `> NUL` and `2> NUL` discard the output as asked.
- **The hints in Settings fit inside the window.** The two long ones under the
  stealth hotkey and the presets wrapped off the right edge; they wrap onto a
  second line now, and the window starts a little wider.
- **One path preview control instead of two.** The toolbar had a button that
  plotted the next move and a checkbox for the pane; ticking Show path now does
  the plotting, so the button is gone.
- **The floating windows can't be collapsed.** Settings, Hotkey Bindings and
  the Debugger used to fold down to their title bars on a stray double click;
  the triangle is gone.
- **Settings says where the profile starts.** A separator and heading now come
  before the humanization sliders, so it reads as one file saved by Save profile
  rather than as part of the window's own hotkey settings.
- **The script keeps its minimum height in a short window.** The log's two
  spacing gaps weren't counted when the layout worked out how small the script
  could get.

## 1.24.0

- **A `PressKey` that can't let go is cleaned up like any other press.** The
  statement never added its key to the list of things held
  for the run, so a release the desktop refused ended there: the macro stopped,
  cleanup released what it knew about, and that key stayed down for whatever you
  did next. The key is on the list from the moment it's sent now, one refused
  release is retried, and one that still fails is attempted again on the way
  out.
- **A collapsed log can be brought back.** Dragging the splitter down put the
  log away and stretched the script into the space the splitter had, which left
  nothing to grab; the splitter keeps its strip. Ticking the Log checkbox also
  clears the collapse instead of showing an empty strip.
- **The window, the tray and the installer use the app's own icon.** They used
  to fall back to the generic Windows one.
- **`undek --version 2> errors.txt` keeps stderr in the file.** Opening a console
  for the windowless app repointed both streams whenever stdout wasn't
  redirected; each stream is now asked separately and only the one that needs a
  console gets one.

## 1.23.1

- **Output from the command line goes where you send it.** `undek --version > version.txt`,
  or piping a `run` into something, used to open a console window for the app and
  put the text there, which left the file empty. When stdout is already redirected
  the app now writes to it instead of opening a console of its own.

## 1.23.0

- **A refused key or click stops the macro now.** Input failures used to be
  logged and stepped over, so `KeyDown("w")` could be dropped and the script
  still waited out the hold, moved the mouse and pressed keys as if `w` were
  down, finishing with a clean-looking log and none of the intended work. A
  failed press, release, move, click or scroll now stops the run with the
  reason in the log and the error dialog. A profile can set
  `"input_failure_policy": "continue"` for the old log-and-carry-on behaviour.
- **Held keys are only the ones that actually went down.** The runtime used to
  count a key as held before the backend answered, so a refused press could be
  released later as though it had landed. A press is now recorded only when the
  backend confirms it, and one that was refused is still released on the way
  out in case it half landed.
- **The log no longer pushes the script off a short window.** Its minimum height
  and the script's now shrink together when there isn't room for both, instead
  of overflowing the editor, and dragging the splitter all the way down puts
  the log away entirely. Double-clicking the splitter brings it back.

## 1.22.0

- **Help → Scripting reference opens something now.** It used to hand the README
to Windows and walk away, and on a machine with no program registered for
`.md` files that produced nothing at all. The menu now checks the file is
really there, opens it in Notepad when the shell refuses it, and says so in the
status bar if neither works. If the README is missing entirely it opens the
copy on GitHub instead of doing nothing.
- **The rest of the Help menu.** There's a Language reference item (the full
grammar), Open macros folder, Open examples folder, Keyboard shortcuts, Report
an issue, and F1 as a shortcut for the reference. `docs/` ships with the
release now, so the README's own link to it isn't dangling after an install.
- **The shortcuts are listed in the app.** Help → Keyboard shortcuts shows
Run, Dry-run, Debug, breakpoints, stepping, Save, New and every global hotkey
exactly as they're currently bound, so the answer doesn't need a trip to the
README.
- **New no longer eats unsaved edits.** Ctrl+N, File → New macro and the sidebar
button now go through the same Save / Discard / Cancel prompt as picking a
another macro, and a save that fails leaves you where you were instead of
quietly moving on.
- **Shortcuts wait for dialogs.** F5 and friends no longer start a run behind an
open confirmation popup, and the pause hotkey is unregistered on shutdown like
the others.
- **The macro list shows the right binding.** A binding used to be matched by
looking for the filename anywhere in the stored path, so `cat.undek` could
pick up `bobcat.undek`'s hotkey.

## 1.21.0

- **The Execution Log can be resized, and starts shorter.** The strip between
  the script and the log can be dragged, and double-clicking it puts the log
  back to its default height. That default is a little smaller than before, so
  a long script isn't squeezed by an empty log pane.
- **Macro file actions moved to right-click.** Duplicate, Rename and Delete are
  on each entry in the macro list now instead of a button row that took two
  lines of the sidebar, and they only act on the macro you selected, so a
  mis-click can't rename the wrong file.
- **The actions that start something have a colour.** Record is a muted red, New
  a blue, Run a green, and Save turns green while the buffer has unsaved
  changes. Everything else keeps the plain grey, so the sidebar reads at a
  glance.
- **The status bar stops repeating itself.** MACROS ON/OFF was already a big
  button at the top of the sidebar, so the bottom bar now shows what is
  happening right now: idle, running or paused, the active profile, and the
  cursor position.
- **Menus say what they do.** Refresh macro list moved from View to File, Path
  preview is one View toggle instead of a View toggle and a Run command, and the
  toolbar and sidebar buttons have tooltips that name their hotkey.
- **A Help menu.** Scripting reference opens the README that ships with the app,
  GitHub repository opens the project page, and About shows the version and
  where macros and examples live.

## 1.20.0

- **A pause pressed as the run starts is no longer swallowed.** Starting a run
  used to clear the pause flag, and the worker reached that line a moment after
  the hotkey did, so a pause pressed too quickly vanished and the macro kept
  going. The pause now belongs to the run it was pressed during and is cleared
  when that run ends, which is also what keeps the next run from inheriting it.
- **A long `Wait` hears the pause.** Waits are slept in short hops and checked
  between them, so a pause lands within a few dozen milliseconds instead of
  after the full delay. A key that is being held, or a cursor partway along a
  humanized path, still finishes that action first, because stopping halfway
  through one would leave it half-done.
- **`check` now reads calls against what the function declared.** A call with
  the wrong number of arguments, or text where the function asked for a number,
  is reported with its line before anything runs, instead of failing once the
  run reaches it. A number expression counts as a number without being worked
  out, since checking has no variables to read.
- **Checking and running look for a picture in the same places.** Both go
  through one resolver now: the path as written, then beside the script, then in
  the app folder. Before this, a picture kept next to a macro passed `check`
  and then failed to load at run time, which made the check wrong in the one
  case it was there to catch.

## 1.19.0

- **A script can be checked without running it.** The Run menu and `undek check
  <file>` report parse errors, calls to functions nothing has registered, and
  pictures that are missing or aren't a BMP it can read, each with its line.
  None of that needs a screen, so the command works in CI and on a script you
  aren't ready to run yet.
- **A running macro can be paused and picked up again.** `Ctrl + Shift + P`
  (rebindable in Settings) holds the run at its next step; pressing it again
  carries on. A pause set before the run starts holds the first step, a new run
  doesn't inherit an old pause, and Stop still ends a paused run rather than
  waiting for a resume.

## 1.18.0

- **Image searches can be limited to a rectangle.** `ImageExists("shop.bmp",
  region=Rect(0, 0, 960, 540))` and the same on `FindImage` only look inside that
  part of the screen, given in desktop coordinates like everything else. Scanning
  a 4K desktop for a 20-pixel icon was most of what a picture loop cost, so this
  is the difference between a loop that keeps up and one that doesn't; it's also
  the way to tell two identical icons in different windows apart. A region that
  hangs off the edge of the screen searches the part that's still on it.

## 1.17.1

- **Looking at the screen keeps the picture for a few milliseconds.** Two checks
  in a row (`if ImageExists(a) {} if ImageExists(b) {}`) used to capture the whole
  desktop twice from the same instant, and a loop with no wait in it could do it
  thousands of times a second. A capture now lasts 10 ms, and sending any input
  throws it away straight away, because that is the thing that changes the screen.

## 1.17.0

- **Two copies of the editor can't run at once any more.** Each copy drove the
  same cursor and neither knew about the other, so a second launch could fire
  macros into whatever the first was doing. Starting the editor again brings the
  running window forward instead. The command line is exempt, so a script can
  still be checked while the editor is open.
- **Recording is refused while a macro is running.** Strokes coming back out of
  the Interception driver look exactly like hardware, so a take started mid-run
  captured the macro's own keys along with yours.
- **Macro names are turned into file names Windows will actually accept.** Only
  spaces and separators used to be replaced, so a name with `?`, `:`, `*` or a
  trailing dot failed to save and the macro simply didn't appear.

## 1.16.0

- **A pixel nobody can read is no longer reported as black.** Off Windows the
  sampler used to answer 0, which is indistinguishable from a genuinely black
  pixel; it says "unreadable" now and the condition is false. Tests inject their
  own sampler, so a colour condition behaves the same wherever it runs instead
  of depending on what happens to be on screen.
- **The colour picker refuses rather than inventing a colour.** A failed read
  used to put `0x000000` into the script and the clipboard as if it had been
  sampled, leaving a `PixelAt(...)` condition that could never be true. It now
  says the pixel couldn't be read and inserts nothing.
- **Rebuilding the hotkey registry says which of three things happened**, rather
  than logging a failure and returning true. All registered, some taken by
  another app, or nothing usable: only the last one is fatal, which is what the
  code already meant and what the command line tool already did.

## 1.15.1

- **Recording no longer starts silently when the hooks fail.** Starting a take
  now waits for the hooks to install and reports the reason if one doesn't, so
  the status line says "Recording didn't start" instead of the editor claiming
  to record while nothing arrives. With only one hook up, the working one is
  taken down too rather than recording half a take.

## 1.15.0

- **A function's declaration is checked when it registers, not when it's called.**
  An argument type the host can't check, a return type that isn't a number or
  text, two arguments with the same name, or a required argument after an
  optional one is refused with the reason instead of quietly doing something
  else later.
- **A function that promises a number and returns text fails the call**, which
  shows up in the Execution Log like any other failure and leaves the script
  running.
- **The VM looks a function up once.** The body and the declaration now come out
  of a single locked lookup, so a registration changing on another thread can't
  hand a call mismatched halves.

## 1.14.1

- **A BMP can't point its pixels into its own header any more.** The offset only
  had to be past 54, so a file claiming a 124-byte header could have its first
  row read out of header bytes. The pixels now have to start after the header,
  whatever size it says it is.

## 1.14.0

- **Profile values that become numbers later are capped.** A hand-edited profile
  could set `steps_per_100px` high enough that the step count overflowed an
  `int` while a path was being built. Everything numeric must now be a real
  number, and the fields that turn into an int, a duration or a tick count have
  ceilings far above anything the editor offers. Loading such a profile is
  refused with the field named.
- **The path generator clamps in floating point before rounding**, so even a
  profile that got past validation can't produce a path full of nonsense.

## 1.13.2

- **Humanized moves obey the coordinate limit.** A plain `MoveTo` already refused
  anything past a million pixels, but `humanize=true` planned a curve straight to
  it and rounded the steps into an `int` that couldn't hold them. The target is
  checked before the branch now, the scheduler refuses a path step that leaves
  the range, and a humanized click whose jitter would push it out is reported
  instead of taken.

## 1.13.1

- **Holding both Shift keys and letting go of the first one released the
  modifier early.** The take wrote `KeyUp("shift")` while the other Shift was
  still down, because the check only looked at keys that had already written a
  KeyDown. The key still held now takes the recording over and its release
  writes the KeyUp, in either order and across a pause.

## 1.13.0

- **Rarely missed inputs are on by default.** The balanced profile now drops the
  odd press at about 0.8%, which is what the shipped `profiles/default.json`
  already said, so the app and the file finally agree. The off preset still
  turns it off, and the checkbox in the profile editor is the way out.
- A test now reads the packaged profile and compares it with the defaults in
  code, so the two can't drift apart again.

## 1.12.0

- **The mouse hotkey decisions are tested.** Which message counts as a press
  (including the double-click spellings that a fast tap produces), which button
  of the two side ones it was, whether the modifiers the binding asks for are
  actually held, and how many presses the queue will keep — all of that now
  lives in `MousePressQueue` with tests behind it. The hook still lets every
  press through untouched.

## 1.11.0

- **The recorder's decision-making is testable.** Turning hook events into
  script lines now lives in `RecorderTape`, away from the low-level hook, so the
  rules that used to be checked by hand on Windows are covered: the two Shift
  keys writing one KeyDown, releases that happen while paused being written on
  resume, a key held through a whole pause staying held, mouse jitter being
  dropped, wheel deltas and the waits in between. Behaviour is unchanged.

## 1.10.0

- **A function that throws no longer ends the run.** An exception from a
  registered function is caught and logged as a failed call, which is the same
  thing as returning false, so the rest of the script still runs.
- **Registrations can be removed.** `FunctionRegistry::remove()` reports whether
  there was anything to take out, and a failed call afterwards behaves exactly
  like calling something that was never registered.
- **Lookups are locked and declarations can be copied out.** `findInfo()` gives
  a copy instead of a pointer into the registry, which could be invalidated by a
  registration on another thread. The registry header now states the rules:
  register before the run, exceptions are the host's problem, removal is for
  teardown, and `kFunctionApiVersion` is there for compatibility checks.

## 1.9.0

- **A dry run no longer opens the input backend.** It used to build the real one,
  which meant loading `interception.dll` and creating a driver context for a run
  that sends nothing; the log now says `backend: none (dry run)`.
- **A profile warning is no longer swallowed when the script succeeds.** Falling
  back to the default profile still runs, and now says so instead of printing a
  plain success line.

## 1.8.1

- **An empty hotkey in `settings.json` no longer replaces the default.** It left
  the app claiming to be enabled with a hotkey that could never be registered.
- **The toggle sound volume is kept between 0 and 100 on load**, instead of
  keeping whatever a hand-edited file said. Settings also have tests now.

## 1.8.0

- **The execution log rotates instead of growing forever.** A long session writes
  a line per statement, and the file had no limit at all. It now rolls over at
  4 MB, keeping the previous file as `undek-<date>.log.1`, so a run that goes
  wrong is still readable without the log filling the disk.

## 1.7.1

- **`interception.dll` is only loaded from the app's own folder** (or system32).
  A plain `LoadLibrary` also searches the working directory and `PATH`, so a
  copy dropped in either of those would have been loaded and run. If you relied
  on putting the DLL on `PATH`, move it next to `undek.exe`.

## 1.7.0

- **A hold is never shorter than a frame.** `Wait(0.025s, humanize=true)` between
  a button press and its release is sampled around the time you asked for, but
  the spread means roughly one hold in twelve came out under 15 ms - shorter
  than a 60 fps frame, so games polling their input simply never saw the button
  go down. That is what "it works but skips some inputs" looked like, and side
  buttons suffered most because their presses are short. Humanized holds now
  have a floor of `min_press_ms` (30 ms by default, settable in the profile
  JSON, `0` to switch it off), and the log says `(press floor)` when it applies.

## 1.6.1

- **Side buttons pass through again.** 1.6.0 stopped a bound side button's press
  from reaching the window underneath, which also swallowed the macro's own
  MouseDown("x1")/MouseDown("x2") when the Interception driver sent them: that
  driver's events reach a Windows hook looking identical to real hardware, so the
  app could not tell its own clicks from yours. Nothing is eaten now, whatever
  the backend. The double-tap fix from 1.6.0 stays.

## 1.6.0

- **Side-button hotkeys no longer miss the second tap.** A quick double tap of
  Mouse4/Mouse5 sends the second press as a `WM_XBUTTONDBLCLK` message, which the
  watcher ignored, so roughly every other fast tap did nothing. Middle, right and
  left binds had the same hole.
- **Inputs are no longer dropped by default.** The "rarely missed inputs"
  humanization option shipped switched on at 0.8%, which deliberately skipped one
  press and its release; a short script lost an input about one run in fifteen.
  It now has to be turned on, and only the Safe and Aggressive presets do.

## 1.5.0

- **A release that fails once is tried again.** A `KeyUp` or `MouseUp` that didn't
  land used to be logged and forgotten, which left that key or button held down
  for whatever you did next. It now gets the same single retry a click's release
  already had.
- **More of the awkward cases are tested.** The randomizer's clamps and rates,
  the recorded-lines round trip, the debugger stepping through a loop, and
  mutated versions of a real BMP and a real script instead of only random junk.

## 1.4.0

- **A template that isn't really a BMP is turned away before it costs anything.**
  The file's size is checked before it's read into memory, so pointing a script
  at a video or an archive by mistake no longer means a huge allocation just to
  find out it isn't a picture.
- **More broken headers are named for what they are.** A file claiming more
  header than it contains, or an impossible number of image planes, gets its own
  message instead of a vague failure.
- **Fuzzers for the parser and the BMP reader**, for anyone with clang and an
  afternoon to spare. The image reader decodes from memory now, so the fuzzer
  doesn't have to write a file for every case it tries.
- **Bytes after the last row are ignored**, which is what some screenshot tools
  leave behind, and saving a frame too large for a BMP's 32-bit size fields now
  says so instead of writing a corrupt file.

## 1.3.0

- **A click doesn't fire when the cursor never got there.** If a move fails - a
  locked desktop, a game swallowing the input - the click is skipped and the log
  says so, instead of pressing wherever the cursor happened to be sitting.
- **A throttled click retries its release.** The slow input path sent the button
  release once and gave up, which could leave the left button held down; it now
  retries once the same way the direct path always has.
- **A script can't overflow into nonsense.** Arithmetic that runs past the
  largest number the app can hold stops the script with a clear error, and
  coordinates, wheel amounts, loop counts and wait timeouts are held inside sane
  limits before they're used.
- **An overshoot stops being a certainty.** On a long move the chance could be
  pushed past 100%, which made every long hop overshoot; it's clamped now.
- **A registered function gets the arguments it asked for.** If a C++ function
  declares its arguments, a call with the wrong number of them or the wrong
  type is turned away with a log line naming the function, instead of arriving
  as a surprise.
- **Typos in a profile are caught.** An unknown `profile` setting in a script is
  an error instead of being quietly ignored, and a misspelled `input_backend` is
  refused instead of quietly acting like SendInput.

## 1.2.0

- **Waits stop burning a core.** They only spin for the last couple of
  milliseconds now instead of the last twenty, which used to keep a core busy
  while nothing was happening.
- **Image checks are cheaper.** The screen capture is reused between checks
  instead of building a new picture every time, `ImageExists` stops at the first
  match instead of scanning the rest of the desktop for a better one, and one
  template written two ways is only loaded once.
- **`PixelAt` stops grabbing a device context for every read**, which was more
  work than the read itself inside `WaitUntil` loops.
- **The log file is written, not reopened.** A run with a lot of statements used
  to open and close the file once per line.
- **The editor stops re-highlighting the whole script every frame.** Lines are
  split and measured when the text changes and reused while you're not typing.
- **The log panel and the macro filter are cached** instead of being rebuilt on
  every frame, and the log list no longer shifts a vector for every line.
- **Recording with both Shift keys down no longer writes a release that didn't
  happen**, or two presses for one key.
- **Toggle sounds don't spawn a thread each time.**
- **A folder that vanishes or is locked can't crash the macro list**, which used
  to throw out of a menu click; the listing uses the non-throwing filesystem
  calls now.
- **Deleting a macro only clears the editor if that macro was the one open.**

## 1.1.0

- **Mouse side-button hotkeys keep up now.** They were checked once per drawn
  frame, so a quick tap could land between two frames and vanish, and a press
  made while a macro was running could eat the next one. They come from a small
  mouse hook on its own thread instead, so nothing is missed and a side button
  feels like a normal hotkey. If the hook can't be installed, Undek quietly goes
  back to the old per-frame check.
- **`listen` mode fires mouse-button bindings.** It only ever watched keyboard
  hotkeys, so a `Mouse4` binding did nothing there.
- **Delete confirmation names the macro.** It says which one is going, not just
  "this macro".
- **Installer:** the Start menu shortcut is a checkbox now instead of always
  being created. It's ticked by default, and unticking it sticks across
  upgrades.

## 1.0.0

- **Installer.** `UndekMacro-1.0.0-setup.exe` installs per-user (no admin
  prompt), with optional desktop shortcut and "start with Windows". The portable
  zip still exists for people who want it.
- **First start sets itself up.** A new install gets the folders it needs, a
  default profile and bindings file, and one starter macro, then shows a short
  welcome panel. The panel appears once; nothing already on disk is overwritten.
- **Version marker.** `.undek-version` records which version last started, which
  is what makes "first start" a real question instead of a guess.
- Comments can sit back to back now, including a bare `//` line. The second
  one in a row used to become a stray token and the script failed to parse.
- The editor caret is back. It was checking whether the *gutter* was focused
  instead of the text, so neither the caret nor the Ln/Col readout ever
  updated.
- Debugger history now describes `Call(...)` statements instead of showing `?`,
  and image conditions instead of `PixelAt(0, 0)`.
- The whole tree is formatted with a pinned `clang-format`, and CI fails on
  formatting, warnings or tests under `-Wall -Wextra -Werror`.
- `docs/architecture.md` explains how a script travels from text to input.

## 0.32.0

- `Click(..., humanize=false)` now lands exactly on the point. It used to pick up
  the profile's cursor noise anyway, while ignoring `radius`/`box_w`/`box_h` for
  the same click. `humanize=false` is now consistently "do exactly this".

## 0.31.0

- Two debugger display bugs, both found by turning on warnings-as-errors.
- Formatting enforced in CI; architecture document added.

## 0.30.0

- Registered script functions can describe themselves: description, typed
  arguments, return type, version. They also get a context with cancellation,
  elapsed/remaining runtime and a log line that lands in the Execution Log.
  The old three-argument registration still works.

## 0.29.0

- The randomization tests actually test the randomization now: seeded
  reproducibility, clamp bounds, drift and noise limits, hit rates, and the hold
  envelope that lets a panic hold stretch past `hold_max`.

## 0.28.0

- The recorder tracks what is physically held separately from what it recorded,
  so pausing and stopping can't leave a key logically stuck, and inserting an
  unbalanced take is refused.

## 0.27.1

- Profiles and bindings load all-or-nothing; a rejected file leaves the current
  one in place. Saving uses a single replace step, so a crash mid-write can't
  truncate a config.
- Reloading bindings replaces them instead of adding a second copy.

## 0.27.0

- Junk input can no longer crash the lexer, parser or BMP loader: a seeded
  robustness test feeds them garbage, and CI runs the suite under ASan/UBSan.

## 0.26.0

- `docs/language.md`, and parse errors now point at a line *and* column.

## 0.25.0

- Typos are rejected instead of ignored: unknown named arguments, non-boolean
  `humanize`, negative sizes or holds, a reversed hold range and negative
  timeouts are all errors. String escapes are decoded only for `\"` and `\\`.

## 0.24.0

- Image handling got limits: oversized BMP dimensions and pixel counts are
  refused, "file isn't there" and "file isn't a picture" are reported
  differently, and a template scan checks the runtime limit as it goes.

## 0.22.2

- Image coordinates are desktop coordinates, so matching works on multi-monitor
  setups with monitors left of or above the primary one.

## 0.22.1

- Stop can't leave input held: releases skip the throttle and the cancel check,
  a failed mouse-up is retried, and every held key/button is released
  individually.
- One run at a time, with Stop never lost between runs.

## 0.22.0

- `undek --version` and `--help`, a CI check on what's inside the release
  package, and a troubleshooting section in the README.

## 0.21.0

- `Call("Name", ...)` runs a function registered in C++.

## 0.20.0

- `var p = FindImage("x.bmp")` gives you the middle of the match, ready for
  `Click(p)`.

## 0.19.0

- `ImageExists("x.bmp")` as a condition, with a per-run template cache.

## 0.18.0

- BMP loading and tolerant template matching, as pure logic with tests.

## 0.17.0

- "Sample this profile" shows what the current settings actually do to a wait.

## 0.16.0

- Profile presets: Off, Safe, Balanced, Aggressive.

## 0.15.1

- A single-run gate, so two macros can't interleave input.

## Before 0.15

Debugger with breakpoints and an execution timeline, input recorder with
pause/resume and Unicode keys, the interactive path editor, numeric variables
and expressions, the visual macro builder with nesting, `Wait`/`Scroll` taking
expressions, multi-error diagnostics, hotkeys and bindings, the tray icon and
stealth mode, and the Interception backend fallback.
