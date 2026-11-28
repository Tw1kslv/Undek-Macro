// A smallest useful plugin: it adds Call("Twice", <number>).
//
// Build on Windows, from the repository root with the Visual Studio tools in
// the path:
//
//   cl /LD /O2 /EHsc /I src examples\plugins\twice.cpp /link /OUT:plugins\twice.dll
//
// Then put the dll in the `plugins` folder next to undek.exe.

#include "script/PluginApi.h"

#include <cstdio>

namespace {

int twice(const UndekPluginValue* args, int count, UndekPluginValue* result, char* error,
          int capacity, void*) {
    if (count < 1 || args[0].kind != 0) {
        std::snprintf(error, static_cast<size_t>(capacity), "Twice needs a number");
        return 0;
    }
    result->kind = 0;
    result->number = args[0].number * 2.0;
    return 1;
}

} // namespace

extern "C" UNDEK_PLUGIN_EXPORT int undek_plugin_register(UndekPluginHost* host) {
    if (!host || host->api_version != UNDEK_PLUGIN_API_VERSION) return 0;

    const UndekPluginArg args[] = {{"value", "number", "the number to double", 0}};
    char error[256] = {0};
    if (!host->add_function(host->host, "Twice", "Doubles a number", args, 1, "number", &twice,
                            nullptr, error, static_cast<int>(sizeof(error)))) {
        return 0;
    }
    host->log(host->host, "twice plugin ready");
    return 1;
}
