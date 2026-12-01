#include "script/BuiltinFunctions.h"

#include <fstream>
#include <sstream>

namespace undek::script {

bool readFile(const std::string& path, std::string& out) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    std::stringstream buffer;
    buffer << file.rdbuf();
    if (file.bad()) return false;
    out = buffer.str();
    return true;
}

std::string readFile(const std::string& path) {
    std::string out;
    readFile(path, out);
    return out;
}

bool writeFile(const std::string& path, const std::string& content) {
    std::ofstream file(path, std::ios::binary);
    if (!file) return false;
    file << content;
    return file.good();
}

} // namespace undek::script
