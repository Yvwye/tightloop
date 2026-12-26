#pragma once

#include <string>

namespace tl {

// Writes to <path>.tmp first, flushes, then atomically replaces <path>.
// A crash or power loss during write can never leave a half-written profile.
bool AtomicWriteFile(const char* path, const std::string& content);

} // namespace tl
