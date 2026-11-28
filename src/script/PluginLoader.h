#pragma once

#include "script/FunctionRegistry.h"

#include <string>
#include <vector>

namespace undek::script {

struct PluginLoadResult {
    // File names that loaded and registered at least one function.
    std::vector<std::string> loaded;
    // Anything skipped or refused, with the reason, ready for the log.
    std::vector<std::string> problems;
    // What a plugin wrote with host->log while registering.
    std::vector<std::string> notes;
    int functions = 0;
};

// Loads every `.dll` (`.so` elsewhere) in `folder`, in name order, and asks each
// one to register its functions with `registry`. A missing folder is not an
// error: it is the normal case for an install that has no plugins.
//
// Libraries that registered something stay loaded for the rest of the process,
// because the function pointers in the registry live inside them.
PluginLoadResult loadPlugins(const std::string& folder, FunctionRegistry& registry);

} // namespace undek::script
