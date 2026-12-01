#include "script/PluginApi.h"

#include <cstdio>
#include <string>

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

int greet(const UndekPluginValue* args, int count, UndekPluginValue* result, char* error,
          int capacity, void*) {
    if (count < 1 || args[0].kind != 1 || !args[0].text) {
        std::snprintf(error, static_cast<size_t>(capacity), "Greet needs a name");
        return 0;
    }
    static std::string line;
    line = "hello " + std::string(args[0].text);
    result->kind = 1;
    result->text = line.c_str();
    return 1;
}

int ping(const UndekPluginValue*, int count, UndekPluginValue* result, char* error, int capacity,
         void*) {
    if (count != 0) {
        std::snprintf(error, static_cast<size_t>(capacity), "Ping takes nothing");
        return 0;
    }
    result->kind = 0;
    result->number = 1.0;
    return 1;
}

} // namespace

extern "C" UNDEK_PLUGIN_EXPORT int undek_plugin_register(UndekPluginHost* host) {
    if (!host || host->api_version != UNDEK_PLUGIN_API_VERSION) return 0;

    char error[256] = {0};
    const UndekPluginArg twice_args[] = {{"value", "number", "the number to double", 0}};
    if (!host->add_function(host->host, "Twice", "Doubles a number", twice_args, 1, "number",
                            &twice, nullptr, error, static_cast<int>(sizeof(error)))) {
        return 0;
    }

    const UndekPluginArg greet_args[] = {{"name", "text", "who to greet", 0}};
    if (!host->add_function(host->host, "Greet", "Says hello", greet_args, 1, "text", &greet,
                            nullptr, error, static_cast<int>(sizeof(error)))) {
        return 0;
    }

    // No arguments is a shape too, so a call that hands this one an argument is
    // refused before the function runs.
    if (!host->add_function(host->host, "Ping", "Takes nothing", nullptr, 0, "number", &ping,
                            nullptr, error, static_cast<int>(sizeof(error)))) {
        return 0;
    }

    // A null array with a positive count has to be refused rather than read. If
    // a host ever accepts it, this plugin refuses to load so the test says so.
    if (host->add_function(host->host, "BadNull", "never registers", nullptr, 1, "", &ping, nullptr,
                           error, static_cast<int>(sizeof(error)))) {
        return 0;
    }

    host->log(host->host, "registered Twice, Greet and Ping");
    return 1;
}
