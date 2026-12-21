// Atomic file replacement (D0004, after Kamata's host/file_bytes.cpp): the bytes go to a temporary file beside the
// target, are flushed to the disk, then the temporary file takes the target's name in one move. A crash or a full
// disk leaves either the old file or the new one, never half of one. For the settings file and the port's saves.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace spe::host {

// Replaces (or creates) `target` with `bytes`; its folder is made when missing. False and `error` set on failure,
// with the target untouched and no temporary file left behind.
bool write_file_atomic(const std::filesystem::path& target, std::string_view bytes, std::string& error);

// The whole file, or false and `error` set.
bool read_file(const std::filesystem::path& path, std::string& bytes, std::string& error);

}  // namespace spe::host
