#include "re_analyzer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace deskbox::re {

static uint16_t ReadU16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

static uint32_t ReadU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

static uint64_t ReadU64LE(const uint8_t* p) {
    return static_cast<uint64_t>(ReadU32LE(p)) |
           (static_cast<uint64_t>(ReadU32LE(p + 4)) << 32);
}

static uint16_t ReadU16BE(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

static std::string EscapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r' || c == '\t') out.push_back(' ');
        else if (c >= 32 && c <= 126) out.push_back(static_cast<char>(c));
    }
    return out;
}

static double ComputeEntropy(const uint8_t* data, size_t len) {
    if (!data || len == 0) return 0.0;
    size_t counts[256] = {};
    for (size_t i = 0; i < len; ++i) counts[data[i]]++;
    double ent = 0.0;
    const double dlen = static_cast<double>(len);
    for (int i = 0; i < 256; ++i) {
        if (counts[i] == 0) continue;
        double p = static_cast<double>(counts[i]) / dlen;
        ent -= p * std::log2(p);
    }
    return ent;
}

static std::string ExtractSampleStrings(const std::vector<uint8_t>& buf) {
    std::vector<std::string> hits;
    std::string cur;
    for (size_t i = 0; i < buf.size() && hits.size() < 10; ++i) {
        unsigned char c = buf[i];
        if (c >= 32 && c <= 126) {
            if (cur.size() < 48) cur.push_back(static_cast<char>(c));
        } else {
            if (cur.size() >= 6) {
                bool interesting = (cur.find(".dll") != std::string::npos ||
                                    cur.find(".DLL") != std::string::npos ||
                                    cur.find(".so") != std::string::npos ||
                                    cur.find("http") != std::string::npos ||
                                    cur.find("UPX") != std::string::npos ||
                                    cur.find("kernel32") != std::string::npos ||
                                    cur.find("KERNEL32") != std::string::npos ||
                                    cur.find("main") != std::string::npos);
                if (interesting) {
                    if (std::find(hits.begin(), hits.end(), cur) == hits.end()) {
                        hits.push_back(cur);
                    }
                }
            }
            cur.clear();
        }
    }
    std::string out;
    for (size_t i = 0; i < hits.size(); ++i) {
        if (i > 0) out += ", ";
        out += hits[i];
    }
    return out;
}

static const char* ElfMachineName(uint16_t m) {
    switch (m) {
        case 3:   return "x86 (32-bit)";
        case 8:   return "MIPS";
        case 40:  return "ARM (armeabi-v7a)";
        case 62:  return "x86_64 (AMD64)";
        case 183: return "ARM64 (aarch64)";
        case 243: return "RISC-V";
        default:  return "Unknown ELF CPU";
    }
}

static const char* PeMachineName(uint16_t m) {
    switch (m) {
        case 0x014c: return "x86 (PE32)";
        case 0x8664: return "x86_64 (PE32+)";
        case 0x01c0:
        case 0x01c4: return "ARM32 (Thumb-2)";
        case 0xaa64: return "ARM64 (Windows)";
        default:     return "Unknown PE CPU";
    }
}

std::string AnalyzeBinaryFileJson(const std::string& path) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        return "{\"ok\":false,\"error\":\"Cannot open file\"}";
    }
    std::streamsize totalSize = ifs.tellg();
    if (totalSize <= 0) {
        return "{\"ok\":false,\"error\":\"Empty file\"}";
    }
    const size_t readLen = static_cast<size_t>(std::min<std::streamsize>(totalSize, 2 * 1024 * 1024));
    std::vector<uint8_t> buf(readLen);
    ifs.seekg(0, std::ios::beg);
    ifs.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(readLen));

    std::string format = "Binary / Unknown";
    std::string arch = "Unknown";
    std::string compat = "Inspect in Kali terminal";
    std::string entryHex = "0x0";
    std::string sectionsSummary;
    int sectionsCount = 0;
    bool packedHint = false;
    bool isDotNet = false;
    double entropy = ComputeEntropy(buf.data(), std::min<size_t>(buf.size(), 262144));

    // 1. ELF32 / ELF64
    if (buf.size() >= 64 && buf[0] == 0x7F && buf[1] == 'E' && buf[2] == 'L' && buf[3] == 'F') {
        bool is64 = (buf[4] == 2);
        bool isLE = (buf[5] == 1);
        uint16_t eType = isLE ? ReadU16LE(&buf[16]) : ReadU16BE(&buf[16]);
        uint16_t eMach = isLE ? ReadU16LE(&buf[18]) : ReadU16BE(&buf[18]);
        uint64_t entry = is64 ? (isLE ? ReadU64LE(&buf[24]) : 0) : (isLE ? ReadU32LE(&buf[24]) : 0);
        sectionsCount = is64 ? (isLE ? ReadU16LE(&buf[60]) : 0) : (isLE ? ReadU16LE(&buf[48]) : 0);

        const char* typeStr = (eType == 2) ? "Executable" : (eType == 3) ? "Shared Object / PIE" : (eType == 1) ? "Relocatable" : "ELF";
        format = std::string(is64 ? "ELF64 " : "ELF32 ") + typeStr + (isLE ? " (LE)" : " (BE)");
        arch = ElfMachineName(eMach);
        char eb[32];
        std::snprintf(eb, sizeof(eb), "0x%llx", static_cast<unsigned long long>(entry));
        entryHex = eb;
        if (eMach == 183) compat = "Native ARM64 (runs directly in Kali)";
        else if (eMach == 62) compat = "x86_64 ELF (run via Box64)";
        else if (eMach == 3) compat = "x86 ELF (32-bit)";
        else compat = "Inspect with readelf / objdump";
        packedHint = (entropy > 7.25);
    }
    // 2. Windows PE32 / PE32+ (.exe / .dll)
    else if (buf.size() >= 64 && buf[0] == 'M' && buf[1] == 'Z') {
        uint32_t peOff = ReadU32LE(&buf[0x3C]);
        if (peOff > 0 && static_cast<size_t>(peOff) + 24 < buf.size() &&
            buf[peOff] == 'P' && buf[peOff + 1] == 'E' && buf[peOff + 2] == 0 && buf[peOff + 3] == 0) {
            uint16_t machine = ReadU16LE(&buf[peOff + 4]);
            sectionsCount = ReadU16LE(&buf[peOff + 6]);
            uint16_t optSize = ReadU16LE(&buf[peOff + 20]);
            size_t optOff = static_cast<size_t>(peOff) + 24;
            uint16_t optMagic = (optOff + 2 <= buf.size()) ? ReadU16LE(&buf[optOff]) : 0;
            bool isPe64 = (optMagic == 0x20b);
            uint32_t entryRva = (optOff + 20 <= buf.size()) ? ReadU32LE(&buf[optOff + 16]) : 0;
            uint16_t subsystem = (optOff + 70 <= buf.size()) ? ReadU16LE(&buf[optOff + 68]) : 0;
            const char* subStr = (subsystem == 2) ? "GUI" : (subsystem == 3) ? "Console" : "Other";

            // Check .NET CLR header directory (dir #14)
            if (isPe64 && optOff + 112 + 15 * 8 <= buf.size()) {
                isDotNet = (ReadU32LE(&buf[optOff + 112 + 14 * 8]) != 0);
            } else if (!isPe64 && optOff + 96 + 15 * 8 <= buf.size()) {
                isDotNet = (ReadU32LE(&buf[optOff + 96 + 14 * 8]) != 0);
            }

            format = std::string(isPe64 ? "PE32+ (64-bit) " : "PE32 (32-bit) ") + subStr + (isDotNet ? " [.NET]" : "");
            arch = PeMachineName(machine);
            char eb[32];
            std::snprintf(eb, sizeof(eb), "0x%x", entryRva);
            entryHex = eb;

            // Parse section names & detect UPX / high entropy packing
            size_t secOff = optOff + optSize;
            int maxSec = std::min(sectionsCount, 12);
            for (int i = 0; i < maxSec && secOff + 40 <= buf.size(); ++i, secOff += 40) {
                char sname[9] = {};
                std::memcpy(sname, &buf[secOff], 8);
                uint32_t rawSz = ReadU32LE(&buf[secOff + 16]);
                uint32_t rawPtr = ReadU32LE(&buf[secOff + 20]);
                if (std::strstr(sname, "UPX") != nullptr || std::strstr(sname, "upx") != nullptr ||
                    std::strstr(sname, "Themida") != nullptr || std::strstr(sname, "VMProtect") != nullptr) {
                    packedHint = true;
                }
                if (rawPtr > 0 && rawSz > 0 && static_cast<size_t>(rawPtr) + 512 <= buf.size()) {
                    size_t sampleLen = std::min<size_t>(rawSz, std::min<size_t>(buf.size() - rawPtr, 65536));
                    double se = ComputeEntropy(&buf[rawPtr], sampleLen);
                    if (se > 7.35) packedHint = true;
                }
                if (!sectionsSummary.empty()) sectionsSummary += ", ";
                sectionsSummary += sname;
            }
            if (machine == 0x8664) {
                compat = isDotNet ? "Box64 + Wine (.NET may need Mono/Wine)" : "Box64 + Wine 11.23 (Recommended)";
            } else if (machine == 0x014c) {
                compat = "32-bit PE32 (Wine WoW64 / limited on ARM64)";
            } else if (machine == 0xaa64) {
                compat = "ARM64 PE (experimental under Wine)";
            }
        } else {
            format = "DOS MZ Executable";
            arch = "x86 16-bit";
            compat = "Legacy DOS binary";
        }
    }
    // 3. Windows MSI / OLE Compound File
    else if (buf.size() >= 8 && buf[0] == 0xD0 && buf[1] == 0xCF && buf[2] == 0x11 && buf[3] == 0xE0) {
        format = "Windows Installer (.MSI / OLE)";
        arch = "x86 / x86_64 Installer";
        compat = "Wine msiexec /i via Box64";
    }
    // 4. Android DEX
    else if (buf.size() >= 8 && buf[0] == 'd' && buf[1] == 'e' && buf[2] == 'x' && buf[3] == '\n') {
        format = "Android Dalvik DEX";
        arch = "DEX Bytecode";
        compat = "Inspect in Kali (strings/python3/jadx)";
    }
    // 5. ZIP / APK / JAR
    else if (buf.size() >= 4 && buf[0] == 'P' && buf[1] == 'K' && buf[2] == 0x03 && buf[3] == 0x04) {
        format = "ZIP / APK / Archive";
        arch = "Container";
        compat = "Extract with unzip / 7z";
    }
    // 6. GZIP / XZ
    else if (buf.size() >= 2 && buf[0] == 0x1F && buf[1] == 0x8B) {
        format = "GZIP Archive (.gz/.tar.gz)";
        arch = "Compressed";
        compat = "Extract in ZX Desktop";
    } else if (buf.size() >= 6 && buf[0] == 0xFD && buf[1] == 0x37 && buf[2] == 0x7A && buf[3] == 0x58) {
        format = "XZ Archive (.xz/.tar.xz)";
        arch = "Compressed";
        compat = "Extract in ZX Desktop";
    }

    if (entropy > 7.45) packedHint = true;
    std::string strs = ExtractSampleStrings(buf);

    std::ostringstream oss;
    oss << "{\"ok\":true"
        << ",\"path\":\"" << EscapeJson(path) << "\""
        << ",\"size_bytes\":" << totalSize
        << ",\"format\":\"" << EscapeJson(format) << "\""
        << ",\"arch\":\"" << EscapeJson(arch) << "\""
        << ",\"entry\":\"" << EscapeJson(entryHex) << "\""
        << ",\"sections_count\":" << sectionsCount
        << ",\"sections\":\"" << EscapeJson(sectionsSummary) << "\""
        << ",\"entropy\":" << (std::round(entropy * 100.0) / 100.0)
        << ",\"packed\":" << (packedHint ? "true" : "false")
        << ",\"dotnet\":" << (isDotNet ? "true" : "false")
        << ",\"compat\":\"" << EscapeJson(compat) << "\""
        << ",\"strings\":\"" << EscapeJson(strs) << "\"}";
    return oss.str();
}

} // namespace deskbox::re
