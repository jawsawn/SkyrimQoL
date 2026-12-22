// Stand-in for the game: imports winhttp.dll the same way and checks that web requests through our DLL
// work. Requests go to a small server inside this program, so nothing leaves the computer.
// Prints one line; SkyrimQoL.log shows what the mod did (there is no game code here, so it must refuse).
#include <winsock2.h>
#include <windows.h>
#include <winhttp.h>
#include <cstdio>
#include <string>
#pragma comment(lib, "ws2_32")

static SOCKET s_listen;
static DWORD WINAPI Serve(void*) {
    for (;;) {
        SOCKET c = accept(s_listen, nullptr, nullptr);
        if (c == INVALID_SOCKET) return 0;
        std::string in;
        char buf[4096];
        size_t body = std::string::npos, need = 0;
        for (int n; (body == std::string::npos || in.size() < body + need) && (n = recv(c, buf, sizeof(buf), 0)) > 0;) {
            in.append(buf, n);
            if (body == std::string::npos && (body = in.find("\r\n\r\n")) != std::string::npos) {
                body += 4;
                const size_t l = in.find("Content-Length: ");
                need = l < body ? atoi(in.c_str() + l + 16) : 0;
            }
        }
        const bool header = in.find("X-Test: 42") != std::string::npos;
        const std::string reply = in.substr(0, in.find(' ')) + (header ? " +header " : " -header ") + (body < in.size() ? in.substr(body) : "");
        const std::string out = "HTTP/1.1 200 OK\r\nX-Reply: hello\r\nConnection: close\r\nContent-Length: " + std::to_string(reply.size()) + "\r\n\r\n" + reply;
        send(c, out.c_str(), static_cast<int>(out.size()), 0);
        shutdown(c, SD_SEND);
        closesocket(c);
    }
}

static int s_callbacks;
static void CALLBACK Status(HINTERNET, DWORD_PTR context, DWORD, LPVOID, DWORD) { if (context == 1234) ++s_callbacks; }

static std::string Request(INTERNET_PORT port, const wchar_t* verb, const char* body) {
    std::string got;
    const DWORD size = static_cast<DWORD>(strlen(body));
    HINTERNET s = WinHttpOpen(L"test", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
    WinHttpSetTimeouts(s, 5000, 5000, 5000, 5000);
    HINTERNET c = WinHttpConnect(s, L"127.0.0.1", port, 0);
    HINTERNET r = WinHttpOpenRequest(c, verb, L"/x", nullptr, nullptr, nullptr, 0);
    WinHttpSetStatusCallback(r, &Status, WINHTTP_CALLBACK_FLAG_ALL_NOTIFICATIONS, 0);
    DWORD retries = 0;
    WinHttpSetOption(r, WINHTTP_OPTION_CONNECT_RETRIES, &retries, sizeof(retries));
    WinHttpAddRequestHeaders(r, L"X-Test: 42", static_cast<DWORD>(-1), WINHTTP_ADDREQ_FLAG_ADD);
    DWORD written = 0, available = 0;
    if (WinHttpSendRequest(r, nullptr, 0, nullptr, 0, size, 1234) && (!size || WinHttpWriteData(r, body, size, &written)) && WinHttpReceiveResponse(r, nullptr)) {
        wchar_t header[64] = L"";
        DWORD len = sizeof(header);
        WinHttpQueryHeaders(r, WINHTTP_QUERY_CUSTOM, L"X-Reply", header, &len, nullptr);
        if (wcscmp(header, L"hello") == 0) got = "hello ";
        while (WinHttpQueryDataAvailable(r, &available) && available) {
            std::string part(available, 0);
            DWORD n = 0;
            WinHttpReadData(r, &part[0], available, &n);
            got.append(part, 0, n);
        }
    }
    WinHttpCloseHandle(r); WinHttpCloseHandle(c); WinHttpCloseHandle(s);
    return got;
}

int main() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    s_listen = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bind(s_listen, reinterpret_cast<sockaddr*>(&a), sizeof(a));
    listen(s_listen, 4);
    int len = sizeof(a);
    getsockname(s_listen, reinterpret_cast<sockaddr*>(&a), &len);
    CloseHandle(CreateThread(nullptr, 0, &Serve, nullptr, 0, nullptr));

    const std::string get = Request(ntohs(a.sin_port), L"GET", ""), post = Request(ntohs(a.sin_port), L"POST", "some data");

    // Every function of the real DLL must exist in the loaded one, under the same name.
    HMODULE loaded = GetModuleHandleW(L"winhttp.dll"), real = LoadLibraryW(L"C:\\Windows\\System32\\winhttp.dll");
    auto* base = reinterpret_cast<BYTE*>(real);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto* ex = reinterpret_cast<IMAGE_EXPORT_DIRECTORY*>(base + nt->OptionalHeader.DataDirectory[0].VirtualAddress);
    auto* names = reinterpret_cast<DWORD*>(base + ex->AddressOfNames);
    DWORD missing = 0;
    for (DWORD i = 0; i < ex->NumberOfNames; ++i) {
        missing += !GetProcAddress(loaded, reinterpret_cast<char*>(base + names[i]));
    }
    printf("own DLL loaded=%s  GET=[%s]  POST=[%s]  callbacks=%s  functions missing=%lu of %lu\n", loaded != real ? "yes" : "no",
        get.c_str(), post.c_str(), s_callbacks > 10 ? "yes" : "NO", missing, ex->NumberOfNames);
    fflush(stdout);
    return 0;
}
