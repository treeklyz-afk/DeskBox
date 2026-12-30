#pragma once

#include <string>

namespace deskbox::re {

// Real C++17 binary reverse-engineering analyzer.
// Parses ELF32/64, PE32/PE32+ (.exe/.dll), MSI/OLE, DEX, APK/ZIP, and archives.
// Returns a compact JSON report with format, arch, endianness, entry point,
// section entropies, packer hints, Wine+Box64 compatibility, and string hints.
std::string AnalyzeBinaryFileJson(const std::string& path);

} // namespace deskbox::re
