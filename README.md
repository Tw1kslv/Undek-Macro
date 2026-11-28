# Undek Macro

Undek Macro is a Windows desktop macro tool and `.undek` script runner written in C++17. It pairs an ImGui editor with natural input timing and curved mouse movement, so macros don't feel robotic.

## Why it is different

- **2.5 MB single executable, about 15 MB of RAM, zero dependencies.** No
  installer required, no .NET, no Electron, no background service. Unzip and run.
- **True hardware level simulation.** The optional Interception driver sends
  scancodes the way a keyboard does, while Wind/Bézier curves, Gaussian fatigue
  and finger overlap shape the movement and the timing the way a hand does.
- **A full IDE, not a text box.** Step debugger with breakpoints and a variable
  view, a Visual Builder for people who don't want to type code, a Live Recorder
  that captures what you actually do, and an interactive path visualiser.

## See the language

```text
profile default_sigma=10

// Wait for the shop to appear, then buy the first row
WaitUntil(ImageExists("shop_button.png", tolerance=12), timeout=15000)
var shop = FindImage("shop_button.png", tolerance=12)
Click(shop, radius=10)
WaitUntil(PixelAt(1200, 240) == 0x39C46B, timeout=4000)
Click(Point(1210, 430), radius=10)
Log("bought the first row")
```

A picture on screen becomes a point you can click. A colour becomes a condition
you can wait on. Nothing needs a semicolon, a header or a build step, and the
whole grammar fits on [one page](docs/language.md).

`examples/showcase_all_features.undek` is the longer tour: a humanized click
with a radius and another inside a box, held keys and side buttons, loops,
window and pixel checks and a scroll, in a script the test suite parses and
dry-runs so it can't drift from the grammar. **Help → Open examples folder**
shows it, or run `undek.exe dry-run examples\showcase_all_features.undek`.

## Screenshots

| | |
|---|---|
| ![The editor](docs/media/editor.png) | ![The visual builder](docs/media/builder.png) |
| **The editor.** Script, macro list, path preview,. | **Visual builder.** Steps built by hand, wrapped in a loop. |
| ![The debugger](docs/media/debugger.png) | ![Recorded actions](docs/media/recorder.png) |
| **Debugger.** Breakpoints, step through, variables and held keys. | **Recorder.** Real input captured, then retimed or trimmed before insert. |

## Installing

Download the latest release from [Releases](https://github.com/Tw1kslv/Undek-Macro/releases/latest). There are two ways to install, and both run the same program.

**Installer (recommended).** Run `UndekMacro-<version>-setup.exe`. It installs for the current user only, into `%LOCALAPPDATA%\Programs\Undek Macro`, and offers a desktop shortcut, "Add to Start menu" and "start with Windows" as optional checkboxes. Your macros, profiles and bindings live in that folder. Uninstalling removes the program and leaves your macros alone.

**Portable zip.** Download `UndekMacro-Windows-x64.zip`, extract it anywhere and run `undek.exe`. The zip already includes `profiles/`, `bindings/`, `examples/`, `plugins/` and `macros/`, so there is nothing else to install.

Either way, the first start creates whatever is missing (folders, a default profile, a starter macro) and shows a short welcome panel once. Nothing that already exists gets overwritten. See [CHANGELOG.md](CHANGELOG.md) for what changed between versions.

### Optional: Interception driver backend

For lower level, silent, driver based input injection (can be more undetected):

1. Download and install the [Interception driver](https://github.com/oblitum/Interception), run `install-interception.exe` as Administrator and reboot.
2. Put `interception.dll` next to `undek.exe`. It isn't bundled here, so build it from the Interception source. The DLL is only loaded from the app's folder (or system32), so a copy sitting somewhere on `PATH` is ignored rather than executed.
3. Set `input_backend` to `interception` (or leave it on `auto`) in the macro settings. The GUI's *Input backend & packet delay* section shows which backend is active.

If the DLL or driver isn't found, Undek falls back to `SendInput`, so this step is entirely optional.

## Features

- **Desktop Editor & Runner:** Create, edit, dry-run and manage `.undek` scripts in one window, with syntax highlighting, line numbers, undo and redo, a live execution log and an interactive path preview. The preview lets you pick the start and target points, bend the curve, wobble and overshoot, and see which parts of the move take the longest. Drag the bar above the log to give the script more room (double-click to reset), right-click the macro list for Duplicate / Rename / Delete, and the **Help** menu opens this README, the grammar in `docs/language.md`, the macros and examples folders and the current shortcuts.

- **Macro Debugger:** Set breakpoints by clicking the line-number gutter, then step through a script statement by statement. The Debugger window shows the paused line, script variables, held keys/buttons and an execution history.

- **Interactive Bind Detection (Keyboard & Mouse Buttons):** Click **Detect** and press any key combo or mouse button (`Mouse4`, `Mouse5`, `Mouse3`, etc.) to bind it directly to a macro. Side buttons go through a small mouse hook rather than a once-per-frame check, so a quick tap still counts and macros that click `x1`/`x2` can't set themselves off.

- **Side-button hotkeys:** A macro bound to Mouse4/Mouse5/Mouse3 works even on a fast double tap, since the second press arrives as a different Windows message. Every press is passed on unchanged, because the Interception driver's events reach a Windows hook looking exactly like hardware, so eating one would also eat the macro's own `MouseDown("x1")`/`MouseDown("x2")`.

- **Global Hotkeys (`Ctrl + Shift + Q` Toggle):** Bind macros to hotkeys that work in the background. `Ctrl + Shift + Q` toggles all macros on and off (with optional sound cues and a volume slider) and stops any running script while releasing held keys. Releasing comes first: mouse-up and key-up skip the throttle and the cancel check, and each held key is released on its own even if one fails, so a Stop can't leave something pressed. Only one macro runs at a time across the editor, hotkeys and `listen`, so a second one is refused ("Another macro is already running"), and starting the editor twice brings the running window forward instead of opening a second copy.

- **Pause (`Ctrl + Shift + P`):** Pauses a running macro at its next step and resumes on the next press. A pause set before the run starts still lands, Stop ends a paused run, and a long `Wait` runs in short hops so the pause takes effect within a few dozen milliseconds. A held key or a cursor partway along a path finishes that action first, so nothing is left pressed or half-moved.

- **Safe saves:** Profiles, bindings and settings go through a temp file and are swapped in one step, so a crash mid-save can't leave a broken config. A profile with a bad value is rejected and the one in use stays as it was.

- **Tray & Stealth Hide Hotkeys:** Hide to the system tray with `Ctrl + Shift + H`, or use the Stealth Hide hotkey (`Ctrl + Shift + X`) to hide the window, taskbar icon and tray icon completely. Pressing it again restores whichever state you had before.

- **Live Coordinate & Color Picker (`Ctrl + Shift + C`):** Press `Ctrl + Shift + C` anywhere to grab the cursor `(x, y)` and the hex pixel color `0xRRGGBB` under your mouse, then append a snippet into the editor and copy it to your clipboard.

- **Template Grab (`Ctrl + Shift + G`):** **Grab picture** in the sidebar, or the hotkey from anywhere, takes one drag on screen: the desktop freezes the moment the grab starts, press the left button and the box grows over that frozen picture, and letting go cuts the box out of it and saves it beside the open macro as a `.bmp`, `.png` or `.jpg` (the box above the button picks which), with the line for it added to the script and the clipboard. The frozen copy is what gets cut, so the picture is exactly what was under the box while it was dragged, with the file name and the live size drawn beside it, and nothing the grab draws can end up inside it. Escape puts the desktop back. A press that never moved leaves the grab armed instead of writing a one pixel picture. It never overwrites an existing picture (it walks `_2`, `_3` and so on), and the name is cleaned up to what Windows and a script can both take. A template can be any of the three, so a crop from any screenshot tool works too.

- **Global Input Recorder:** Click **Record** to hook live keyboard and mouse actions (with real wait times) and insert them into your script. Keys with no friendly name are stored as raw scancodes (for example `KeyDown("scan:0x1e")`), so a take doesn't quietly lose a press, and they play back through both backends. Cursor movement, the wheel and side buttons are captured too, **Pause** lets you skip a section while keeping one take, and Undek ignores its own injected input. A small **RECORDER ON** strip stays on screen during a take. Stop Rec opens **Recorded actions**, where you can retime, untick, reorder or delete steps, and left drags show as one group. Releases are never lost: a key released while paused gets its `KeyUp` when you resume, stopping closes out anything still pressed, and Insert refuses a take that would leave something held down.

- **Visual Macro Builder:** A window in **View → Visual builder** where you pick an action (wait, move, click, press/hold a key, hold/release a mouse button, scroll), fill in the coordinates or name, and add it to a list. **Insert into script** appends the generated `.undek` code, so people who don't want to type code can still build a macro, and the result is ordinary script you can edit by hand later. Tick steps and wrap them in a `loop`, an `if WindowTitle(...)`, an `if PixelAt(...)`, an `if ColorExists(...)` or an `if ImageExists(...)` to repeat or guard part of the sequence, and press **Add here** on a block to put the next steps inside it. Ticks work at any depth, so a selection inside a block gets wrapped inside that block.

- **Per-Window Auto-Profile Switching:** Switches humanization profiles automatically based on which window title is focused.

- **Humanized Timing & Mouse Movement:**
  - *Presets:* The Timing section has four one-click presets: Safe, Balanced, Aggressive and Off. They fill in the humanization sliders below and leave your safety limits, required window and input backend untouched, so picking one mid-session won't loosen a cap. Save the profile if you want to keep the result.
  - *Delay diagnostics:* **Sample this profile** in the Timing section times a typical 40 ms wait 400 times and prints min / p10 / median / p90 / max, so you can see what a profile actually does before trusting it on a real macro. It only reads the timers, nothing is sent to the game.
  - *Gaussian Delays:* Waits use bell-curve timing rather than fixed sleeps.
  - *Fatigue & Focus Cycles:* Shifts base speeds by 5 to 15% and widens timing spread every 2 to 3 minutes.
  - *Micro Stalls:* Occasional 180 to 350 ms hesitation pauses between actions.
  - *Key Hold & Finger Overlap:* Hold times scale independently from transit waits, with occasional longer holds and slight finger overlap (`MouseDown` firing just before `KeyUp` finishes). The `hold_min`/`hold_max` you give are the base range, and hold scaling plus the occasional panic stretch can take a hold outside it, about 15% short and up to the configured panic multiplier long. `humanize=false` sticks to the range exactly.
  - *Rarely Missed Inputs:* A small configurable chance to skip a complete press and release pair without ever leaving a key held down.
  - *Curved Mouse Paths:* Moves along smooth Bézier curves with Fitts-style speed scaling, subtle wobble and occasional target overshoot. The curve, the speed and the settling after an overshoot are three separate settings now: a speed curve (minimum jerk, ease in-out or asymmetric), the target width the Fitts timing assumes, the sampling interval, and how many points the settle takes. The Movement section of the profile sets all four. A `Click` with a `radius` passes that radius along as the target width, so a wide button is reached faster than a single pixel.
  - *Input Backends:* Supports Win32 `SendInput`, optional hardware scancode injection via `interception.dll`, and a minimum inter-packet delay (15 to 20 ms by default). Packet spacing applies to discrete key/button events only, while cursor movement keeps its own path timing so mouse paths stay smooth.

## Plugins

Functions written in C++ can be added to the scripting language without rebuilding
Undek. Drop a library in the `plugins` folder next to `undek.exe` and it is loaded
on start:

```cpp
#include "script/PluginApi.h"

static int twice(const UndekPluginValue* args, int count, UndekPluginValue* result, char* error,
                 int capacity, void*) {
    if (count < 1) {
        snprintf(error, capacity, "Twice needs a number");
        return 0;
    }
    result->number = args[0].number * 2;
    return 1;
}

extern "C" UNDEK_PLUGIN_EXPORT int undek_plugin_register(UndekPluginHost* host) {
    const UndekPluginArg args[] = {{"value", "number", "the number to double", 0}};
    char error[256];
    return host->add_function(host->host, "Twice", "Doubles a number", args, 1, "number",
                              &twice, nullptr, error, sizeof(error));
}
```

Then `Call("Twice", 21)` prints `42` in the log. A plugin declares its argument
names and types, so a bad call is refused before your function sees it, and it
runs with the same rights the app already has: it can read the screen, send
input and write files. That is why the folder sits beside the executable and
isn't searched on `PATH`. The ABI, the version field and a worked example are in
[plugins/README.md](plugins/README.md).

## Building

Requirements: Windows 10/11, Visual Studio (MSVC with C++17) and CMake 3.20+. Code is formatted with `clang-format` 23.1.5 (see `.clang-format`). If you want to work on it, [docs/architecture.md](docs/architecture.md) explains how a script travels from text to injected input.

```powershell
cmake -B build -DUNDEK_BUILD_TESTS=OFF
cmake --build build --config Release
```

Configure needs the single-header `nlohmann/json` 3.11.3. CMake fetches it into the build folder and checks it against a pinned SHA256. If you're building offline, drop the header at `third_party/nlohmann/json.hpp`, or configure with `-DUNDEK_JSON_DIR=<folder that contains nlohmann/json.hpp>` and CMake won't touch the network. PNG and JPEG decoding comes from `third_party/stb_image.h`, which is vendored, so nothing is fetched for it.

This builds `build\Release\undek.exe`. Run it with no arguments for the GUI, or use the CLI:

```powershell
.\build\Release\undek.exe
.\build\Release\undek.exe run examples\showcase_all_features.undek
.\build\Release\undek.exe dry-run examples\reaction_test.undek
.\build\Release\undek.exe check examples\showcase_all_features.undek
.\build\Release\undek.exe listen --bindings bindings\default.json
.\build\Release\undek.exe --version
```

`run` and `dry-run` exit with `0` when the script finishes and `1` when the file, the profile or the script itself is bad, so they're safe to call from a batch file. `check` reads a script without running it and exits `1` on a parse error, a `Call` to a name nothing registered or one whose arguments don't fit its declaration, or a picture that's missing or isn't a picture it can read. Pictures are looked for in the same places a run looks: the path as written, then beside the script, then in the app folder. It needs no screen, so it works in CI. `--version` and `--help` print and exit `0`.

In `listen` mode the macro hotkeys still respond while a script is running, and the stop hotkey cancels the running macro the first time you press it. Press it again with nothing running to turn the macros off. Only one macro runs at a time there too, so a hotkey pressed while the editor is mid-run just logs that something is already running.

### Testing

```powershell
cmake -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

`test_script` covers the language, the VM, the debugger, the image and colour conditions and the visual builder (everything it writes is handed to the real parser, so builder and language can't drift apart), plus every file in `examples/`, parsed and dry-run, so a bundled example can't rot. `test_vision` covers the image readers, the template search and the colour search, `test_robustness` feeds junk to the lexer, parser and BMP loader with a fixed seed, `test_functions` the contract a callable C++ function keeps (what `add()` accepts, how a call is measured against its declaration, lookups while other threads register and remove), `test_plugin` builds a real plugin library and loads it through the loader, `test_gaussian` the timing distributions (seeded reproducibility, clamp bounds, drift and noise limits, miss and overlap rates) and `test_bezier` the path generator (endpoints, curvature, and that the speed curve, target width, sampling interval and correction count each do what they say). None of them pull in the Windows GUI or the input layer, so they build and run on Linux too, which is where I run them before touching anything real. CI repeats the suite under AddressSanitizer and UBSan (`tests-sanitizers`) to catch memory mistakes in the image and parsing code, and once more with gcovr (`coverage`) so a change that adds code and no tests shows up as a drop in the report.

The Windows job doesn't stop at building the zip: it runs the packaged `undek.exe`, asks for `--version`, and runs `undek check` over every example in the package, so a release that builds but can't start is caught before it's uploaded.

The lexer, the parser and the BMP reader also have libFuzzer targets in `fuzz/`, for clang builds:

```powershell
cmake -B build-fuzz -DUNDEK_BUILD_FUZZERS=ON -DUNDEK_BUILD_TESTS=OFF -DCMAKE_CXX_COMPILER=clang++
cmake --build build-fuzz --config Release
.\build-fuzz\Release\fuzz_script.exe
.\build-fuzz\Release\fuzz_bmp.exe
```

Both take an optional folder to keep a corpus in. Without one they start from nothing and find their own way in. The BMP target calls the in-memory decoder, so it doesn't write a file for every case.

The `Fuzz` workflow runs both on a nightly timer, seeds them from `examples/`, and keeps the corpus between runs, so an input that took an hour to find doesn't have to be found again. A crash stops the job and the input is attached to it. That file goes into `tests/` as a fixed case rather than being left for the fuzzer to rediscover.

## If Something Is Wrong

- **Nothing happens in the game.** Some games ignore `SendInput` on purpose. Try the Interception backend (above), but if it still doesn't work the game is probably filtering driver input too, and there's not much a user mode tool can do about it.
- **Input goes to the wrong window.** Windows only delivers input to the focused window. Use `require_window` in the profile, or `if WindowTitle("...")` in the script, so a run doesn't spray keys into whatever got focus.
- **Clicks work but the game ignores them.** Several games ignore injected clicks while their window isn't in the foreground, and some only accept clicks that arrive with a matching cursor position. Keep `humanize=true` and don't move the mouse yourself during a run.
- **An antivirus flags `undek.exe`.** Global key hooks plus input injection is exactly what a keylogger looks like, and unsigned builds get flagged by heuristics. A local build from source is usually trusted more, and adding an exclusion is the other option.
- **Hotkeys do nothing in an elevated app.** Windows blocks a normal-integrity process from injecting into an admin window. Run both elevated or neither.
- **`ImageExists` never matches.** The template has to be an uncompressed 24 or 32 bit BMP, a PNG or a JPEG, and a PNG with transparency is compared by its colour channels. HDR, fullscreen-exclusive modes and DPI scaling can change the pixels. A little `tolerance` covers fading and compression, a lot of it starts matching the wrong thing. `scale=` covers a display that draws the picture larger or smaller than the file, `ignore=` covers the part of the picture that keeps changing, and the log's "closest was at ... and needs tolerance N" line says which of those you are actually looking at.
- **`FindColor` picks the wrong pixel.** It returns the first match in reading order, so two similar colours on screen will surprise you. Narrow it with `region=Rect(...)` and a `tolerance`, or use `FindColorSpiral(..., from=Point(x, y))` to take the match nearest a point you know.
- **Colours in the picker are off.** HDR displays and Windows colour management can shift what you see from what `GetPixel` returns. Disable HDR while picking colours.

## Default Hotkeys

| Hotkey | Action |
|--------|--------|
| `Ctrl + Shift + Q` | Toggle all macros ON / OFF (also stops any running macro) |
| `Ctrl + Shift + H` | Show / hide window to the system tray |
| `Ctrl + Shift + X` | Stealth hide (hides window, taskbar and tray icon, press again to restore the previous state) |
| `Ctrl + Shift + C` | Capture cursor `(x, y)` and pixel color `0xRRGGBB` into the editor |
| `F5` / `F6` | Run / Dry-run the open script |
| `F7` | Start a debugger session (pauses before the first statement) |
| `F9` | Toggle breakpoint at the caret line |
| `F10` / `F8` | Step / Continue while the debugger is paused |
| `Ctrl + S` / `Ctrl + N` | Save script / New macro |
| `F1` | Open the scripting reference |

All hotkeys can be changed in **Settings** or **Hotkey Bindings** with the **Detect** button, and **Help → Keyboard shortcuts** always shows what they are set to right now.

## All Functions (`.undek` Script Reference)

Every statement, every argument and every error lives in
[docs/language.md](docs/language.md): the conditions, the picture search
arguments, the key names, the timing rules and the safety limits. It is one
page, **Help** opens it, and `undek check` holds a script to the same rules.

## License

MIT. Use it, change it and share it as long as the copyright notice and permission notice travel with it. The full terms are in [LICENSE](LICENSE).
