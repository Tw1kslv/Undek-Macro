# Plugins

A plugin is a DLL in the `plugins` folder next to `undek.exe` (a `.so` on other
systems, which is only useful for the tests). It adds functions to the scripting
language, so `Call("Twice", 21)` works without rebuilding Undek.

```
undek.exe
plugins/
  hello.dll
```

On start, every `.dll` in that folder is opened in name order and asked to
register its functions. The folder is optional: no folder, no plugins, no error. First start makes one anyway.
A plugin that fails to load says why and the rest still load.

## The interface

`src/script/PluginApi.h` is the whole contract, and it is plain C so a plugin can
be built with another compiler or by hand. The short version:

```cpp
#include "script/PluginApi.h"

static int twice(const UndekPluginValue* args, int count, UndekPluginValue* result, char* error,
                 int capacity, void* user) {
    if (count < 1 || args[0].kind != 0) {
        snprintf(error, capacity, "Twice needs a number");
        return 0;
    }
    result->kind = 0;
    result->number = args[0].number * 2.0;
    return 1;
}

extern "C" UNDEK_PLUGIN_EXPORT int undek_plugin_register(UndekPluginHost* host) {
    if (!host || host->api_version != UNDEK_PLUGIN_API_VERSION) return 0;
    const UndekPluginArg args[] = {{"value", "number", "the number to double", 0}};
    char error[256];
    return host->add_function(host->host, "Twice", "Doubles a number", args, 1, "number",
                              &twice, nullptr, error, sizeof(error));
}
```

The example is also in `examples/plugins/twice.cpp`, and the loader test builds
a small plugin from `tests/test_plugin_hello.cpp` on every run.

## What the host gives you

- `add_function` registers one function. Its declaration is checked against
  every call before your code runs, so `args` always has the shape you asked
  for. Optional arguments have to come after required ones.
- `log` writes a line into the app's log. Called during registration it goes to
  the console, called during a run it goes to the Execution Log.
- `is_cancelled` is 1 while the run that called you has been asked to stop, so a
  long loop can give up instead of finishing.
- `struct_size` and `api_version` let you refuse a host you don't understand.
  Bump `UNDEK_PLUGIN_API_VERSION` in a fork only when a field changes meaning.

Text values are UTF 8. A function that returns text sets `result.kind = 1` and
`result.text` to a buffer that has to stay alive until the function returns,
because the host copies it immediately. Returning 0 with a message in `error`
logs `[call] Name failed: ...` and the script carries on.

## Building one

Windows, from a command prompt with the Visual Studio tools:

```bat
cl /LD /O2 /EHsc /I src twice.cpp /link /OUT:plugins\hello.dll
```

From CMake, a `MODULE` library with `src` on its include path is the same thing.
The export macro is in `PluginApi.h`, since a static library with no exported
symbol gives the loader nothing to call.

## What a plugin can do

Everything the app can. It runs in the same process with the same rights, which
means it can read the screen, send input and write any file the user can write.
That is also true of a `.undek` script, so it doesn't widen what a macro can do,
but it does mean a plugin is code you chose to run. That is why the loader looks
in one folder beside the executable, never on `PATH` and never in the folder the
script came from.
