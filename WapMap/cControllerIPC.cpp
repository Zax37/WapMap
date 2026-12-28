#include "cControllerIPC.h"
#include "globals.h"
#include "states/editing_ww.h"

#ifndef _WIN32
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

// The running editor listens on a socket in a directory only this user can access.
static sockaddr_un SocketAddress() {
    const char *runtime = getenv("XDG_RUNTIME_DIR");
    const std::string path = runtime && *runtime ? std::string(runtime) + "/wapmap.sock"
                                                 : Platform::UserFile("wapmap.sock");
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    if (path.size() < sizeof(address.sun_path))
        strcpy(address.sun_path, path.c_str());
    return address;
}

cServerIPC::cServerIPC() {
    const sockaddr_un address = SocketAddress();
    bOk = false;
    // Only one editor runs at a time, so an existing socket was left by one that crashed.
    if (address.sun_path[0]) {
        unlink(address.sun_path);
        iSocket = socket(AF_UNIX, SOCK_STREAM, 0);
        bOk = iSocket >= 0 && bind(iSocket, (const sockaddr *) &address, sizeof(address)) == 0 &&
              listen(iSocket, 8) == 0 && fcntl(iSocket, F_SETFL, O_NONBLOCK) == 0 &&
              fcntl(iSocket, F_SETFD, FD_CLOEXEC) == 0;
    }
    if (bOk)
        GV->Console->Printf("~g~Listening for other instances.");
    else
        GV->Console->Printf("~r~Failed to listen for other instances: ~y~%s~r~.", strerror(errno));
}

cServerIPC::~cServerIPC() {
    if (iSocket >= 0) close(iSocket);
    if (bOk) unlink(SocketAddress().sun_path);
}

bool cServerIPC::Think() {
    if (!bOk) return false;
    const int client = accept(iSocket, NULL, NULL);
    if (client < 0) return false;

    // the message is sent right after connecting, but don't let a broken sender stop the editor
    const timeval timeout{1, 0};
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    std::string message;
    char buffer[4096];
    for (ssize_t length; message.size() < 65536 && (length = read(client, buffer, sizeof(buffer))) > 0;)
        message.append(buffer, length);
    close(client);

    if (message.size() < 2 || message[0] != WM_IPC_OPENFILE) return false;
    GV->Console->Printf("~g~- Remote procedure: open map. Path: %s", message.c_str() + 1);
    GV->editState->vstrMapsToLoad.emplace_back(message.substr(1));
    return true;
}

cClientIPC::cClientIPC() {
    bConnected = false;
    Connect();
}

cClientIPC::~cClientIPC() {
    if (iSocket >= 0) close(iSocket);
}

bool cClientIPC::Connect() {
    if (bConnected) return true;
    const sockaddr_un address = SocketAddress();
    iSocket = socket(AF_UNIX, SOCK_STREAM, 0);
    bConnected = iSocket >= 0 && connect(iSocket, (const sockaddr *) &address, sizeof(address)) == 0;
    return bConnected;
}

bool cClientIPC::RemoteOpenMap(const char *szPath) {
    if (!bConnected) return false;
    const std::string message = std::string(1, WM_IPC_OPENFILE) + szPath;
    signal(SIGPIPE, SIG_IGN); // the other editor may be closing
    size_t sent = 0;
    while (sent < message.size()) {
        const ssize_t length = write(iSocket, message.data() + sent, message.size() - sent);
        if (length <= 0) return false;
        sent += length;
    }
    return true;
}
#else

cServerIPC::cServerIPC() {
    hMailslot = CreateMailslot(WM_MAILSLOT, 0, 0, NULL);
    if (hMailslot == INVALID_HANDLE_VALUE) {
        GV->Console->Printf("~r~Failed to create mailslot: ~y~%d~r~.", GetLastError());
        bOk = 0;
    } else {
        GV->Console->Printf("~g~Mailslot created.");
        bOk = 1;
    }
}

cServerIPC::~cServerIPC() {
    if (bOk)
        CloseHandle(hMailslot);
}

bool cServerIPC::Think() {
    if (!bOk) return false;
    DWORD msgSize;
    bool err;

    err = GetMailslotInfo(hMailslot, 0, &msgSize, 0, 0);

    if (!err)
        GV->Console->Printf("~r~Failed to retrieve mailslot data: ~y~%s~r~.", GetLastError());
    else if (msgSize != (DWORD) MAILSLOT_NO_MESSAGE) {
        GV->Console->Printf("~w~Mailslot message received of ~y~%d ~w~bytes.", msgSize);
        void *buffer;
        buffer = GlobalAlloc(GMEM_FIXED, msgSize);
        if (!buffer)
            GV->Console->Printf("~r~- Error allocating memory for mailslot message.");
        else {
            DWORD numRead;
            err = ReadFile(hMailslot, buffer, msgSize, &numRead, 0);
            if (!err)
                GV->Console->Printf("~r~- Error reading mailslot message: ~y~%d~r~.", GetLastError());
            else if (msgSize != numRead)
                GV->Console->Printf("~r~- Error reading mailslot message, not enough data.");
            else {
                char *msg = (char *) buffer;
                if (msg[0] == WM_IPC_OPENFILE) {
                    GV->Console->Printf("~g~- Remote procedure: open map. Path: %s", &msg[1]);
                    GV->editState->vstrMapsToLoad.emplace_back(&(msg[1]));
                }
                GlobalFree(buffer);
                return true;
            }
        }
    }
    return false;
}

cClientIPC::cClientIPC() {
    bConnected = false;
    Connect();
}

cClientIPC::~cClientIPC() {

}

bool cClientIPC::Connect() {
    if (bConnected) return 1;
    hMailslot = CreateFile(WM_MAILSLOT, GENERIC_WRITE, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (hMailslot == INVALID_HANDLE_VALUE) {
        //GV->Console->Printf("~r~Unable to connect to mailslot: ~y~%s~r~.", GetLastError());
    } else {
        bConnected = 1;
    }
    return bConnected;
}

bool cClientIPC::RemoteOpenMap(const char *szPath) {
    if (!bConnected) return 0;
    int len;
    char *msg;

    if (szPath[0] == '"') {
        len = strlen(szPath) - 1;
        msg = new char[len + 1];
        for (int i = 1; i < len; i++) msg[i] = szPath[i];
    } else {
        len = strlen(szPath) + 1;
        msg = new char[len + 1];
        for (int i = 1; i < len; i++) msg[i] = szPath[i - 1];
    }
    msg[len] = '\0';
    msg[0] = WM_IPC_OPENFILE;

    bool err;
    DWORD numWritten;

    err = WriteFile(hMailslot, msg, len + 1, &numWritten, 0);
    if (!err) {
        //GV->Console->Printf("~r~Unable to send IPC message: ~y~%s~r~.", GetLastError());
        return 0;
    }
    if (numWritten != len + 1) {
        //GV->Console->Printf("~r~Error sending IPC message, not enough data send.");
        return 0;
    }
    return 1;
}
#endif
