#ifndef H_C_RANDOMACCESSFILE
#define H_C_RANDOMACCESSFILE

#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

// Read-only file with positional reads. There's no shared cursor, so many threads may read at once.
class cRandomAccessFile {
public:
    cRandomAccessFile() = default;

    explicit cRandomAccessFile(const char *path) { Open(path); }

    ~cRandomAccessFile() { Close(); }

    cRandomAccessFile(const cRandomAccessFile &) = delete;

    cRandomAccessFile &operator=(const cRandomAccessFile &) = delete;

#ifdef _WIN32
    bool Open(const char *path) {
        Close();
        hFile = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        return IsOpen();
    }

    void Close() {
        if (IsOpen()) CloseHandle(hFile);
        hFile = INVALID_HANDLE_VALUE;
    }

    bool IsOpen() const { return hFile != INVALID_HANDLE_VALUE; }

    bool Read(unsigned int offset, void *dest, unsigned int len) const {
        OVERLAPPED position = {};
        position.Offset = offset;
        DWORD read = 0;
        return IsOpen() && ReadFile(hFile, dest, len, &read, &position) && read == len;
    }

private:
    HANDLE hFile = INVALID_HANDLE_VALUE;
#else
    bool Open(const char *path) {
        Close();
        fd = open(path, O_RDONLY);
        return IsOpen();
    }

    void Close() {
        if (IsOpen()) close(fd);
        fd = -1;
    }

    bool IsOpen() const { return fd >= 0; }

    bool Read(unsigned int offset, void *dest, unsigned int len) const {
        return IsOpen() && pread(fd, dest, len, offset) == static_cast<ssize_t>(len);
    }

private:
    int fd = -1;
#endif
};

#endif // H_C_RANDOMACCESSFILE
