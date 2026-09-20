#include "platform/save_game_file.hpp"

#include <windows.h>
#include <cstring>
#include <limits>

namespace cpa
{
namespace
{
class FileHandle final
{
public:
    explicit FileHandle(HANDLE handle) :
        m_handle(handle)
    {
    }

    ~FileHandle()
    {
        Close();
    }

    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;

    HANDLE Get() const
    {
        return m_handle;
    }

    bool IsValid() const
    {
        return m_handle != INVALID_HANDLE_VALUE;
    }

    bool Close()
    {
        if (!IsValid())
        {
            return true;
        }
        const HANDLE handle = m_handle;
        m_handle = INVALID_HANDLE_VALUE;
        return CloseHandle(handle) != FALSE;
    }

private:
    HANDLE m_handle;
};
} // namespace

bool SaveGameFile::Read(const char* path, void* buffer, std::size_t capacity, std::size_t& size)
{
    size = 0;
    if (!path || !*path || !buffer || !capacity)
    {
        return false;
    }
    FileHandle file(
        CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)
    );
    if (!file.IsValid())
    {
        return false;
    }
    LARGE_INTEGER length{};
    if (!GetFileSizeEx(file.Get(), &length) || length.QuadPart <= 0 || static_cast<unsigned long long>(length.QuadPart)
        > capacity || static_cast<unsigned long long>(length.QuadPart) > (std::numeric_limits<DWORD>::max)())
    {
        return false;
    }
    const auto expected = static_cast<DWORD>(length.QuadPart);
    DWORD read = 0;
    if (!ReadFile(file.Get(), buffer, expected, &read, nullptr) || read != expected)
    {
        return false;
    }
    if (!file.Close())
    {
        return false;
    }
    size = expected;
    return true;
}

bool SaveGameFile::Replace(const char* path, const void* buffer, std::size_t size)
{
    if (!path || !*path || !buffer || !size || size > (std::numeric_limits<DWORD>::max)())
    {
        return false;
    }
    constexpr char suffix[] = ".new";
    char temporary[MAX_PATH]{};
    // Preserve the previous sidecar path reserve, including its spare byte.
    if (std::strlen(path) + sizeof(suffix) >= sizeof(temporary))
    {
        return false;
    }
    std::strcpy(temporary, path);
    std::strcat(temporary, suffix);
    FileHandle file(CreateFileA(temporary, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!file.IsValid())
    {
        return false;
    }
    DWORD written = 0;
    const bool complete = WriteFile(file.Get(), buffer, static_cast<DWORD>(size), &written, nullptr) != FALSE && written
                          == size && FlushFileBuffers(file.Get()) != FALSE;
    const bool closed = file.Close();
    if (!complete || !closed)
    {
        DeleteFileA(temporary);
        return false;
    }
    if (!MoveFileExA(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        DeleteFileA(temporary);
        return false;
    }
    return true;
}
} // namespace cpa
