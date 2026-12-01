#pragma once

// The C interface a plugin DLL exports. It is plain C on purpose: a plugin can
// be built with another toolchain, another standard library, or by hand, and
// the only thing that has to match is this struct.
//
// A plugin is a library in the app's `plugins` folder that exports
//
//     extern "C" int undek_plugin_register(UndekPluginHost* host);
//
// It is called once, after the app starts and before any script runs. It can
// call host->add_function any number of times and return 0 to say it refused to
// load. Returning 0 after registering something leaves those registrations in
// place, so register only what you know works.
//
// A plugin runs with the full rights of the app: it can write files, read the
// screen and send input. That is the same power a `.undek` script already has
// through the built in statements, which is why the folder is next to the exe
// rather than anywhere on PATH, but it is still code the user chose to drop in.
//
// Bump UNDEK_PLUGIN_API_VERSION when a field of either struct changes meaning,
// and a plugin that asks for a version it doesn't know can refuse to load.

#include <cstddef>

#define UNDEK_PLUGIN_API_VERSION 1

// What a plugin has to export, as a plain string so a build of the app without
// this header still names it.
#define UNDEK_PLUGIN_ENTRY "undek_plugin_register"

// Put this in front of the entry point, or the library has no symbol to find.
#if defined(_WIN32)
#define UNDEK_PLUGIN_EXPORT __declspec(dllexport)
#elif defined(__GNUC__)
#define UNDEK_PLUGIN_EXPORT __attribute__((visibility("default")))
#else
#define UNDEK_PLUGIN_EXPORT
#endif

extern "C" {

// Argument and result values. Text is UTF 8. A function that returns text sets
// `text` to a buffer that stays valid until the function returns, because the
// host copies it straight away.
typedef struct UndekPluginValue {
    int kind; // 0 is a number, 1 is text
    double number;
    const char* text;
} UndekPluginValue;

// One argument in a function's declaration. `type` is "number", "text" or empty
// for either, and the host checks a call against it before the function runs.
typedef struct UndekPluginArg {
    const char* name;
    const char* type;
    const char* description;
    int optional;
} UndekPluginArg;

// Returns 1 on success. On failure write a reason into `error` and return 0:
// the host logs it and the script carries on, which is the same thing that
// happens when a built in statement's runtime check fails.
typedef int (*UndekPluginFunction)(const UndekPluginValue* args, int count,
                                   UndekPluginValue* result, char* error, int error_capacity,
                                   void* user);

typedef struct UndekPluginHost {
    int api_version;
    size_t struct_size;
    void* host;

    // Registers `fn` as the script function `name`. Returns 1 on success, and
    // fills `error` with the reason otherwise (a bad name, a name that is
    // already taken, optional arguments that come before required ones).
    // `arg_count` of 0 means the function takes no arguments at all, and a
    // positive count needs a non null `args` array.
    int (*add_function)(void* host, const char* name, const char* description,
                        const UndekPluginArg* args, int arg_count, const char* returns,
                        UndekPluginFunction fn, void* user, char* error, int error_capacity);

    // Writes a line into the app's log. Useful from add_function, where there is
    // no script running yet.
    void (*log)(void* host, const char* message);

    // 1 while the script that is calling this function has been asked to stop,
    // so a long loop in a plugin can give up.
    int (*is_cancelled)(void* host);
} UndekPluginHost;

typedef int (*UndekPluginRegister)(UndekPluginHost* host);

} // extern "C"
