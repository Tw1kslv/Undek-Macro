#include "script/PluginLoader.h"

#include "script/PluginApi.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <mutex>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace undek::script {
namespace {

// The context of the call in progress, so a plugin that asks whether the run
// was cancelled can get an honest answer. Runs are serialised by RunSlot, and a
// thread local keeps a second run on another thread from seeing this one's.
thread_local const FunctionContext* g_call_context = nullptr;

// Every library that registered something. Deliberately never freed: the
// registry holds function pointers into these, and a script may still call one.
std::vector<void*>& loadedLibraries() {
    static std::vector<void*> libraries;
    return libraries;
}

struct HostState {
    FunctionRegistry* registry = nullptr;
    PluginLoadResult* result = nullptr;
    std::string name;
};

void copyError(char* buffer, int capacity, const std::string& message) {
    if (!buffer || capacity <= 0) return;
    const size_t room = static_cast<size_t>(capacity) - 1;
    const size_t n = (std::min)(message.size(), room);
    std::memcpy(buffer, message.data(), n);
    buffer[n] = '\0';
}

int addFunction(void* host, const char* name, const char* description, const UndekPluginArg* args,
                int arg_count, const char* returns, UndekPluginFunction fn, void* user, char* error,
                int error_capacity) {
    auto* state = static_cast<HostState*>(host);
    if (!state || !state->registry) {
        copyError(error, error_capacity, "the plugin host is gone");
        return 0;
    }
    if (!fn) {
        copyError(error, error_capacity, "a function needs a body");
        return 0;
    }
    if (arg_count < 0 || arg_count > 32) {
        copyError(error, error_capacity, "a function can declare 0 to 32 arguments");
        return 0;
    }
    // A count without an array would be read straight through this loop, so it
    // is a refusal here rather than a crash during registration.
    if (arg_count > 0 && !args) {
        copyError(error, error_capacity, "a function that declares arguments needs the array");
        return 0;
    }

    FunctionInfo info;
    info.name = name ? name : "";
    info.description = description ? description : "";
    info.returns = returns ? returns : "";
    // A plugin's declaration is the whole contract, so no arguments means
    // exactly none rather than the unconstrained shape an old C++ registration
    // got from saying nothing.
    info.exact_arguments = true;
    // Where the function came from, which is what the registry shows in a
    // listing and what a status line would name.
    info.version = state->name;
    for (int i = 0; i < arg_count; ++i) {
        ArgumentInfo arg;
        if (args[i].name) arg.name = args[i].name;
        if (args[i].type) arg.type = args[i].type;
        if (args[i].description) arg.description = args[i].description;
        arg.optional = args[i].optional != 0;
        info.arguments.push_back(std::move(arg));
    }

    struct Entry {
        UndekPluginFunction fn = nullptr;
        void* user = nullptr;
    } entry{fn, user};

    ContextScriptFunction wrapper = [entry](const std::vector<ScriptValue>& call_args,
                                            const FunctionContext& context, ScriptValue& result,
                                            std::string& why) {
        std::vector<UndekPluginValue> values;
        values.reserve(call_args.size());
        for (const auto& value : call_args) {
            UndekPluginValue out;
            out.kind = value.kind == ScriptValue::Kind::Text ? 1 : 0;
            out.number = value.number;
            // The text stays alive for the whole call, since it points into the
            // vector the VM handed us.
            out.text = value.kind == ScriptValue::Kind::Text ? value.text.c_str() : nullptr;
            values.push_back(out);
        }

        UndekPluginValue produced{};
        produced.kind = 0;
        char message[256] = {0};
        const FunctionContext* previous = g_call_context;
        g_call_context = &context;
        int ok = 0;
        try {
            ok = entry.fn(values.empty() ? nullptr : values.data(), static_cast<int>(values.size()),
                          &produced, message, static_cast<int>(sizeof(message)), entry.user);
        } catch (...) {
            g_call_context = previous;
            why = "threw an exception";
            return false;
        }
        g_call_context = previous;

        if (!ok) {
            why = message[0] ? message : "failed";
            return false;
        }
        if (produced.kind == 1) {
            result = ScriptValue::str(produced.text ? produced.text : "");
        } else {
            result = ScriptValue::num(produced.number);
        }
        return true;
    };

    std::string problem;
    if (!state->registry->add(info, std::move(wrapper), problem)) {
        copyError(error, error_capacity, problem);
        return 0;
    }
    ++state->result->functions;
    return 1;
}

void logMessage(void* host, const char* message) {
    if (!message) return;
    if (g_call_context && g_call_context->log) {
        g_call_context->log(message);
        return;
    }
    auto* state = static_cast<HostState*>(host);
    if (state && state->result) state->result->notes.push_back(state->name + ": " + message);
}

int isCancelled(void*) {
    return g_call_context && g_call_context->cancelled() ? 1 : 0;
}

template<typename T> T symbolAs(void* symbol) {
    static_assert(sizeof(T) == sizeof(symbol), "a function pointer has to fit where a symbol does");
    T out;
    std::memcpy(&out, &symbol, sizeof(out));
    return out;
}

bool isPluginFile(const std::filesystem::path& path) {
#ifdef _WIN32
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext == ".dll";
#else
    return path.extension() == ".so";
#endif
}

void* openLibrary(const std::filesystem::path& path) {
#ifdef _WIN32
    // LOAD_WITH_ALTERED_SEARCH_PATH resolves the plugin's own dependencies
    // beside itself, and never from the working folder, so a stray dll next to
    // a script isn't picked up instead of the one that was meant.
    return static_cast<void*>(
        LoadLibraryExW(path.wstring().c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH));
#else
    return dlopen(path.string().c_str(), RTLD_NOW | RTLD_LOCAL);
#endif
}

std::string libraryError() {
#ifdef _WIN32
    return "error " + std::to_string(GetLastError());
#else
    const char* why = dlerror();
    return why && *why ? std::string(why) : std::string("unknown error");
#endif
}

void closeLibrary(void* handle) {
#ifdef _WIN32
    FreeLibrary(static_cast<HMODULE>(handle));
#else
    dlclose(handle);
#endif
}

} // namespace

PluginLoadResult loadPlugins(const std::string& folder, FunctionRegistry& registry) {
    PluginLoadResult result;
    if (folder.empty()) return result;

    std::error_code ec;
    const std::filesystem::path dir(folder);
    if (!std::filesystem::is_directory(dir, ec)) return result;

    std::vector<std::filesystem::path> files;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code file_ec;
        if (!it->is_regular_file(file_ec)) continue;
        if (!isPluginFile(it->path())) continue;
        files.push_back(it->path());
    }
    if (ec) {
        result.problems.push_back("couldn't list " + folder + ": " + ec.message());
        return result;
    }
    // Name order, so two plugins that want the same function name resolve the
    // same way on every start.
    std::sort(files.begin(), files.end());

    for (const auto& file : files) {
        const std::string label = file.filename().string();
        void* handle = openLibrary(file);
        if (!handle) {
            result.problems.push_back(label + " couldn't be loaded (" + libraryError() + ")");
            continue;
        }

        void* symbol = nullptr;
#ifdef _WIN32
        symbol = reinterpret_cast<void*>(
            GetProcAddress(static_cast<HMODULE>(handle), UNDEK_PLUGIN_ENTRY));
#else
        symbol = dlsym(handle, UNDEK_PLUGIN_ENTRY);
#endif
        if (!symbol) {
            result.problems.push_back(label + " does not export " + UNDEK_PLUGIN_ENTRY);
            closeLibrary(handle);
            continue;
        }

        HostState state;
        state.registry = &registry;
        state.result = &result;
        state.name = label;

        UndekPluginHost host{};
        host.api_version = UNDEK_PLUGIN_API_VERSION;
        host.struct_size = sizeof(UndekPluginHost);
        host.host = &state;
        host.add_function = &addFunction;
        host.log = &logMessage;
        host.is_cancelled = &isCancelled;

        const int before = result.functions;
        int ok = 0;
        try {
            ok = symbolAs<UndekPluginRegister>(symbol)(&host);
        } catch (...) {
            result.problems.push_back(label + " threw while registering");
        }
        if (!ok) {
            result.problems.push_back(label + " refused to load");
        }
        if (result.functions > before) {
            result.loaded.push_back(label);
            loadedLibraries().push_back(handle);
        } else {
            // Nothing of it is reachable, so unloading can't leave the registry
            // pointing into freed code.
            closeLibrary(handle);
        }
    }
    return result;
}

} // namespace undek::script
