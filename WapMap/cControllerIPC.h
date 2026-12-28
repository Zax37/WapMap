#ifndef H_C_PIPECTRL
#define H_C_PIPECTRL

#include <string>
#ifdef _WIN32
#include <windows.h>
#endif

#define WM_MAILSLOT "\\\\.\\mailslot\\WapMap"

#define WM_IPC_OPENFILE 1

class cClientIPC {
private:
#ifdef _WIN32
    HANDLE hMailslot;
#else
    int iSocket = -1;
#endif
    bool bConnected;
public:
    cClientIPC();

    ~cClientIPC();

    bool RemoteOpenMap(const char *szPath);

    bool IsConnected() { return bConnected; };

    bool Connect();
};

class cServerIPC {
private:
    bool bOk;
#ifdef _WIN32
    HANDLE hMailslot;
#else
    int iSocket = -1;
#endif
public:
    cServerIPC();

    ~cServerIPC();

    bool Think();

    bool IsOk() { return bOk; };
};

#endif
