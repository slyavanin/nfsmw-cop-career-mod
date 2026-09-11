#include "core/logger.hpp"

#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace cpa {

namespace {

class CLogFileSink final
{
public:
    CLogFileSink()
    {
        InitializeCriticalSection(&m_lock);
    }

    ~CLogFileSink()
    {
        if (m_file != INVALID_HANDLE_VALUE)
        {
            CloseHandle(m_file);
            m_file = INVALID_HANDLE_VALUE;
        }
        DeleteCriticalSection(&m_lock);
    }

    void Write(const char* message)
    {
        if (!message)
        {
            return;
        }

        EnterCriticalSection(&m_lock);
        if (m_file == INVALID_HANDLE_VALUE)
        {
            m_file = CreateFileA(
                "SCRIPTS\\CopPlayerAlly.log",
                FILE_APPEND_DATA,
                FILE_SHARE_READ | FILE_SHARE_WRITE,
                nullptr,
                OPEN_ALWAYS,
                FILE_ATTRIBUTE_NORMAL,
                nullptr);
        }
        if (m_file != INVALID_HANDLE_VALUE)
        {
            constexpr char kPrefix[] =
                "[CopPlayerAlly] ";
            constexpr char kNewline[] = "\r\n";
            static constexpr std::size_t kLineCapacity = 2048;
            char line[kLineCapacity]{};
            std::size_t cursor = 0;
            std::memcpy(
                line + cursor,
                kPrefix,
                sizeof(kPrefix) - 1u);
            cursor += sizeof(kPrefix) - 1u;
            const std::size_t maximumMessage =
                sizeof(line) - cursor -
                (sizeof(kNewline) - 1u);
            const std::size_t messageLength =
                std::min(
                    std::strlen(message),
                    maximumMessage);
            std::memcpy(
                line + cursor,
                message,
                messageLength);
            cursor += messageLength;
            std::memcpy(
                line + cursor,
                kNewline,
                sizeof(kNewline) - 1u);
            cursor += sizeof(kNewline) - 1u;

            DWORD written = 0;
            WriteFile(
                m_file,
                line,
                static_cast<DWORD>(cursor),
                &written,
                nullptr);
        }
        LeaveCriticalSection(&m_lock);
    }

private:
    CRITICAL_SECTION m_lock{};
    HANDLE m_file = INVALID_HANDLE_VALUE;
};

CLogFileSink& GetLogFileSink()
{
    static CLogFileSink sink;
    return sink;
}

} // namespace

void Logger::Write(const char* message, bool appendToFile) {
    if (!message) return;

    constexpr char kPrefix[] = "[CopPlayerAlly] ";
    OutputDebugStringA(kPrefix);
    OutputDebugStringA(message);
    OutputDebugStringA("\n");
    if (!appendToFile) return;

    GetLogFileSink().Write(message);
}

}  // namespace cpa
