#include "script/PluginLoader.h"

#include <iostream>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool ok, const std::string& what) {
    if (!ok) {
        std::cerr << "FAIL: " << what << "\n";
        ++g_failures;
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: test_plugin <folder holding the test plugin>\n";
        return 1;
    }
    const std::string folder = argv[1];

    auto& registry = undek::script::FunctionRegistry::global();
    const undek::script::PluginLoadResult result = undek::script::loadPlugins(folder, registry);

    check(result.loaded.size() == 1, "one plugin loads");
    check(result.functions == 3, "the plugin registered its three functions");
    check(result.problems.empty(), "a working plugin has nothing to report");
    check(result.notes.size() == 1, "what the plugin logged came through");

    undek::script::FunctionInfo info;
    check(registry.findInfo("Twice", info), "the plugin's function is in the registry");
    check(info.arguments.size() == 1 && info.arguments[0].type == "number",
          "the declaration travelled with the function");
    check(info.returns == "number", "the return type travelled too");

    undek::script::ContextScriptFunction twice;
    check(registry.findContext("Twice", twice), "the function can be looked up for a call");
    std::vector<undek::script::ScriptValue> args{undek::script::ScriptValue::num(21.0)};
    undek::script::ScriptValue out;
    std::string error;
    // Guarded, because calling an empty std::function throws and takes the exit
    // code with it, which hides the check that says what went wrong.
    check(twice && twice(args, undek::script::FunctionContext{}, out, error),
          "the plugin function runs");
    check(out.kind == undek::script::ScriptValue::Kind::Number && out.number == 42.0,
          "the plugin's answer arrives");

    // The declaration is what holds a bad call, so a plugin never sees one.
    std::vector<undek::script::ScriptValue> wrong{undek::script::ScriptValue::str("no")};
    std::string mismatch;
    check(!undek::script::FunctionRegistry::checkSignature(info, wrong, mismatch),
          "a text argument is refused where a number is declared");

    std::vector<undek::script::ScriptValue> greet_args{undek::script::ScriptValue::str("there")};
    check(twice && !twice(greet_args, undek::script::FunctionContext{}, out, error),
          "the plugin reports its own failure instead of returning junk");

    undek::script::ContextScriptFunction greet;
    check(registry.findContext("Greet", greet), "a function that returns text is registered");
    std::vector<undek::script::ScriptValue> hello{undek::script::ScriptValue::str("there")};
    check(greet && greet(hello, undek::script::FunctionContext{}, out, error),
          "the text function runs");
    check(out.kind == undek::script::ScriptValue::Kind::Text && out.text == "hello there",
          "the text result is copied out before the plugin's buffer goes away");

    // A plugin that declared no arguments declared a shape, not a silence.
    undek::script::FunctionInfo ping_info;
    check(registry.findInfo("Ping", ping_info), "a function with no arguments is registered");
    check(ping_info.arguments.empty(), "and it declared none");
    check(undek::script::FunctionRegistry::checkSignature(ping_info, {}, error),
          "a zero argument declaration takes zero arguments");
    std::string arity_error;
    check(!undek::script::FunctionRegistry::checkSignature(
              ping_info, {undek::script::ScriptValue::num(1)}, arity_error),
          "and refuses the argument it was handed");

    undek::script::FunctionInfo bad;
    check(!registry.findInfo("BadNull", bad),
          "a null argument array with a positive count is refused");

    // A C++ registration that said nothing stays unconstrained.
    undek::script::FunctionInfo anything;
    anything.name = "Anything";
    check(undek::script::FunctionRegistry::checkSignature(
              anything, {undek::script::ScriptValue::num(1)}, error),
          "a registration that declared nothing still takes any arguments");

    // Loading the same folder twice must not duplicate anything.
    const undek::script::PluginLoadResult again = undek::script::loadPlugins(folder, registry);
    check(again.loaded.empty(), "a second load doesn't register the same plugin again");

    // A folder that isn't there is the normal case, not a failure.
    const undek::script::PluginLoadResult missing =
        undek::script::loadPlugins(folder + "/does_not_exist", registry);
    check(missing.loaded.empty() && missing.problems.empty(), "a missing plugin folder is silent");
    check(undek::script::loadPlugins("", registry).problems.empty(),
          "an empty folder name is fine");

    if (g_failures) {
        std::cerr << g_failures << " failure(s)\n";
        return 1;
    }
    std::cout << "PASS\n";
    return 0;
}
