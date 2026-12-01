#pragma once

#include <string>

namespace undek::script {

std::string readFile(const std::string& path);
// The same read, reporting whether it happened. An empty file is a successful
// read of nothing, which is not the same answer as a file that couldn't be
// opened, and the editor's autosave recovery has to tell the two apart. It reads
// in text mode like the other one, so a CRLF file still comes back with LF line
// endings, which is what the parser, the CLI and the editor already see.
bool readFile(const std::string& path, std::string& out);
bool writeFile(const std::string& path, const std::string& content);

} // namespace undek::script
