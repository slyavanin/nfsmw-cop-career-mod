#include "core/logger.hpp"

#include <windows.h>

#include <cstring>

namespace cpa {

void Logger::Write(const char* message, bool appendToFile) {
    if (!message) return;

    constexpr char kPrefix[] = "[CopPlayerAlly] ";
    constexpr char kNewline[] = "\r\n";
    OutputDebugStringA(kPrefix);
    OutputDebugStringA(message);
    OutputDebugStringA("\n");
    if (!appendToFile) return;

    HANDLE file = CreateFileA(
        "SCRIPTS\\CopPlayerAlly.log", FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;

    DWORD written = 0;
    WriteFile(file, kPrefix, sizeof(kPrefix) - 1, &written, nullptr);
    WriteFile(
        file, message, static_cast<DWORD>(std::strlen(message)),
        &written, nullptr);
    WriteFile(file, kNewline, sizeof(kNewline) - 1, &written, nullptr);
    CloseHandle(file);
}

}  // namespace cpa
