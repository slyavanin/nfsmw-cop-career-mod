#pragma once

namespace cpa
{
class Logger final
{
public:
    // DebugLog controls file output; debugger output remains available at every level.
    static void SetFileLoggingEnabled(bool enabled);
};

void NFSLog(const char* message);
void NFSLogWarning(const char* message);
void NFSLogError(const char* message);
void NFSLogAlways(const char* message);
void NFSLogDebug(const char* message);
} // namespace cpa
