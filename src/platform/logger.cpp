#include "platform/logger.hpp"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <string>

namespace cpa
{
namespace
{
std::atomic<bool> g_fileLoggingEnabled{false};

class CLogSink final
{
public:
    CLogSink()
    {
        InitializeCriticalSection(&m_lock);
    }

    ~CLogSink()
    {
        if (m_file != INVALID_HANDLE_VALUE)
        {
            CloseHandle(m_file);
        }
        DeleteCriticalSection(&m_lock);
    }

    void Write(const char* level, const char* message, bool always)
    {
        if (!message)
        {
            return;
        }

        SYSTEMTIME time{};
        GetLocalTime(&time);
        char prefix[64]{};
        std::snprintf(
            prefix, sizeof(prefix), "[%04u-%02u-%02u %02u:%02u:%02u.%03u] [%s] [",
            static_cast<unsigned>(time.wYear), static_cast<unsigned>(time.wMonth),
            static_cast<unsigned>(time.wDay), static_cast<unsigned>(time.wHour),
            static_cast<unsigned>(time.wMinute), static_cast<unsigned>(time.wSecond),
            static_cast<unsigned>(time.wMilliseconds), level
        );

        // Each physical line gets the same timestamp and level, including multiline messages.
        std::string output;
        const char* begin = message;
        const char* cursor = message;
        do
        {
            while (*cursor && *cursor != '\r' && *cursor != '\n')
            {
                ++cursor;
            }
            output += prefix;
            output.append(begin, static_cast<std::size_t>(cursor - begin));
            output += "]\r\n";
            if (*cursor == '\r')
            {
                ++cursor;
                if (*cursor == '\n')
                {
                    ++cursor;
                }
            }
            else if (*cursor == '\n')
            {
                ++cursor;
            }
            begin = cursor;
        } while (*cursor);

        EnterCriticalSection(&m_lock);
        OutputDebugStringA(output.c_str());
        if (always || g_fileLoggingEnabled.load(std::memory_order_relaxed))
        {
            if (m_file == INVALID_HANDLE_VALUE)
            {
                m_file = CreateFileA(
                    "SCRIPTS\\CopPlayerAlly.log", FILE_APPEND_DATA,
                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                    OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr
                );
            }
            if (m_file != INVALID_HANDLE_VALUE)
            {
                DWORD written = 0;
                WriteFile(m_file, output.data(), static_cast<DWORD>(output.size()), &written, nullptr);
            }
        }
        LeaveCriticalSection(&m_lock);
    }

private:
    CRITICAL_SECTION m_lock{};
    HANDLE m_file = INVALID_HANDLE_VALUE;
};

CLogSink& GetLogSink()
{
    static CLogSink sink;
    return sink;
}
} // namespace

void Logger::SetFileLoggingEnabled(bool enabled)
{
    g_fileLoggingEnabled.store(enabled, std::memory_order_relaxed);
}

void NFSLog(const char* message)
{
    GetLogSink().Write("INFO", message, false);
}

void NFSLogWarning(const char* message)
{
    GetLogSink().Write("WARNING", message, false);
}

void NFSLogError(const char* message)
{
    GetLogSink().Write("ERROR", message, false);
}

void NFSLogAlways(const char* message)
{
    GetLogSink().Write("ALWAYS", message, true);
}

void NFSLogDebug(const char* message)
{
    GetLogSink().Write("DEBUG", message, false);
}
} // namespace cpa
