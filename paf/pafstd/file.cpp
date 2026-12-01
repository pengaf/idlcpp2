#include "file.h"
#include "file.ic"
#include "file.mh"
#include "file.mc"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <string>

BEGIN_PAFSTD

static std::wstring utf8_to_wide(const char* s)
{
    if (!s)
    {
        return {};
    }
    int len = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (len <= 0)
    {
        return {};
    }
    std::wstring w(len - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), len);
    return w;
}

namespace
{
    constexpr File::Handle invalid_handle = File::Handle(INVALID_HANDLE_VALUE);

    inline HANDLE ToWin32(File::Handle h)
    {
        return reinterpret_cast<HANDLE>(h);
    }
}

bool File::IsValidHandle(Handle handle)
{
    return invalid_handle != handle;
}

File::Handle File::Open(string_t utf8Path, OpenMode mode)
{
    DWORD access = 0;
    DWORD creation = OPEN_EXISTING;

    switch (mode)
    {
    case OpenMode::read_only:
        access = GENERIC_READ;
        creation = OPEN_EXISTING;
        break;
    case OpenMode::write_truncate:
        access = GENERIC_WRITE;
        creation = CREATE_ALWAYS;
        break;
    case OpenMode::read_write:
        access = GENERIC_READ | GENERIC_WRITE;
        creation = OPEN_ALWAYS;
        break;
    default:
        return invalid_handle;
    }

    std::wstring path = utf8_to_wide(utf8Path.c_str());

    HANDLE handle = CreateFileW(
        path.c_str(),
        access,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        creation,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if (INVALID_HANDLE_VALUE == handle)
    {
        return invalid_handle;
    }
    return File::Handle(handle);
}

bool File::Read(size_t& bytesRead, Handle handle, byte_t* buffer, size_t size)
{
    bytesRead = 0;
    if (!IsValidHandle(handle))
    {
        return false;
    }
    DWORD read = 0;
    BOOL ok = ReadFile(
        ToWin32(handle),
        buffer,
        static_cast<DWORD>(size),
        &read,
        nullptr
    );
    bytesRead = static_cast<size_t>(read);
    return ok != FALSE;
}

bool File::Write(size_t& bytesWritten, Handle handle, const byte_t* buffer, size_t size)
{
    bytesWritten = 0;
    if (!IsValidHandle(handle))
    {
        return false;
    }

    DWORD written = 0;
    BOOL ok = WriteFile(
        ToWin32(handle),
        buffer,
        static_cast<DWORD>(size),
        &written,
        nullptr
    );
    bytesWritten = static_cast<size_t>(written);
    return ok != FALSE;
}

bool File::Seek(Handle handle, int64_t offset, File::SeekMode mode)
{
    if (!IsValidHandle(handle))
    {
        return false;
    }

    DWORD moveMethod = FILE_BEGIN;
    switch (mode)
    {
    case SeekMode::begin:
        moveMethod = FILE_BEGIN;
        break;
    case SeekMode::end:
        moveMethod = FILE_END;
        break;
    case SeekMode::current:
        moveMethod = FILE_CURRENT;
        break;
    default:
        return false;
    }

    LARGE_INTEGER distance;
    distance.QuadPart = offset;
    LARGE_INTEGER newPos = {};
	BOOL result = SetFilePointerEx(ToWin32(handle), distance, &newPos, moveMethod);
	return result != FALSE;
}

bool File::Tell(uint64_t& position, Handle handle)
{
    position = 0;
    if (!IsValidHandle(handle))
    {
        return false;
    }
    LARGE_INTEGER zero = {};
    LARGE_INTEGER newPos = {};
    if (!SetFilePointerEx(ToWin32(handle), zero, &newPos, FILE_CURRENT))
    {
        return false;
    }
    position = static_cast<uint64_t>(newPos.QuadPart);
    return true;
}

bool File::Size(uint64_t& size, Handle handle)
{
    size = 0;
    if (!IsValidHandle(handle))
    {
        return false;
    }
    LARGE_INTEGER fileSize = {};
    if (!GetFileSizeEx(ToWin32(handle), &fileSize))
    {
        return false;
    }
    size = static_cast<uint64_t>(fileSize.QuadPart);
    return true;
}

bool File::Close(Handle handle)
{
    if (!IsValidHandle(handle))
    {
        return false;
    }
    bool result = CloseHandle(ToWin32(handle));
	return result != FALSE;
}


END_PAFSTD

#elif defined(__EMSCRIPTEN__) || defined(__linux__) || defined(__APPLE__)
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>

BEGIN_PAFSTD

namespace 
{
    constexpr File::Handle invalid_handle = static_cast<File::Handle>(-1);
    inline int ToFd(File::Handle h) 
    {
        return static_cast<int>(h);
    }
}

bool File::IsValidHandle(Handle handle)
{
    return invalid_handle != handle;
}

File::Handle File::Open(string_t utf8Path, OpenMode mode)
{
    int flags = 0;
    mode_t perm = 0644;

    switch (mode)
    {
    case OpenMode::read_only:
        flags = O_RDONLY;
        break;
    case OpenMode::write_truncate:
        flags = O_WRONLY | O_CREAT | O_TRUNC;
        break;
    case OpenMode::read_write:
        flags = O_RDWR | O_CREAT;
        break;
    default:
        return invalid_handle;
    }

    int fd = ::open(utf8Path.c_str(), flags, perm);
    if (fd < 0)
    {
        return invalid_handle;
    }

    return static_cast<Handle>(fd);
}

bool File::Read(size_t& bytesRead, Handle handle, byte_t* buffer, size_t size)
{
    bytesRead = 0;
    if (!IsValidHandle(handle))
    {
        return false;
    }

    ssize_t n = ::read(ToFd(handle), buffer, size);
    if (n < 0)
    {
        return false;
    }

    bytesRead = static_cast<size_t>(n);
    return true;
}

bool File::Write(size_t& bytesWritten, Handle handle, const byte_t* buffer, size_t size)
{
    bytesWritten = 0;
    if (!IsValidHandle(handle))
    {
        return false;
    }

    ssize_t n = ::write(ToFd(handle), buffer, size);
    if (n < 0)
    {
        return false;
    }

    bytesWritten = static_cast<size_t>(n);
    return true;
}

bool File::Seek(Handle handle, int64_t offset, SeekMode mode)
{
    if (!IsValidHandle(handle))
    {
        return false;
    }

    int whence = SEEK_SET;
    switch (mode)
    {
    case SeekMode::begin:
        whence = SEEK_SET;
        break;
    case SeekMode::end:
        whence = SEEK_END;
        break;
    case SeekMode::current:
        whence = SEEK_CUR;
        break;
    default:
        return false;
    }

    off_t ret = ::lseek(ToFd(handle), static_cast<off_t>(offset), whence);
    return ret != static_cast<off_t>(-1);
}

bool File::Tell(uint64_t& position, Handle handle)
{
    position = 0;
    if (!IsValidHandle(handle))
    {
        return false;
    }

    off_t ret = ::lseek(ToFd(handle), 0, SEEK_CUR);
    if (ret == static_cast<off_t>(-1))
    {
        return false;
    }

    position = static_cast<uint64_t>(ret);
    return true;
}

bool File::Size(uint64_t& size, Handle handle)
{
    size = 0;
    if (!IsValidHandle(handle))
    {
        return false;
    }

    struct stat st;
    if (::fstat(ToFd(handle), &st) != 0)
    {
        return false;
    }

    size = static_cast<uint64_t>(st.st_size);
    return true;
}

bool File::Close(Handle handle)
{
    if (!IsValidHandle(handle))
    {
        return false;
    }
    return ::close(ToFd(handle)) == 0;
}

END_PAFSTD

#endif


