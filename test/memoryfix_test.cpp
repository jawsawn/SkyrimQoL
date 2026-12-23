// Lets the real SkyrimSE.exe's own code release real textures on this computer's graphics card, and measures how much
// graphics memory is still in use afterwards. "original" as second argument leaves the game's code as it is.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/memoryfix.h"
#include <d3d11.h>
#include <dxgi1_4.h>
#include <string>
#pragma comment(lib, "d3d11")
#pragma comment(lib, "dxgi")

struct Texture { ID3D11Texture2D* picture; IUnknown* other; ID3D11ShaderResourceView* view; uint64_t info; long users, pad; };
static ID3D11Device* g_device;
static ID3D11DeviceContext* g_context;
static IDXGIAdapter3* g_adapter;
static int g_freed;
static void Freed(void*, size_t) { ++g_freed; }

static double UsedMB() {
    g_context->ClearState();
    g_context->Flush();
    Sleep(250);
    g_context->Flush();
    DXGI_QUERY_VIDEO_MEMORY_INFO info{};
    g_adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info);
    return info.CurrentUsage / 1048576.0;
}

static bool OpenGraphics() {
    IDXGIFactory1* factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return false;
    IDXGIAdapter *one, *best = nullptr;
    SIZE_T most = 0;
    for (UINT i = 0; factory->EnumAdapters(i, &one) == S_OK; ++i) {
        DXGI_ADAPTER_DESC d;
        one->GetDesc(&d);
        if (d.DedicatedVideoMemory > most) { most = d.DedicatedVideoMemory; best = one; }
    }
    return best && SUCCEEDED(best->QueryInterface(&g_adapter)) && SUCCEEDED(D3D11CreateDevice(best, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0,
        nullptr, 0, D3D11_SDK_VERSION, &g_device, nullptr, &g_context));
}

// Loads and releases 64 textures of 4 MB, a few times. Returns how much more memory is in use at the end.
static double Travel(int rounds, bool inUse) {
    static const std::vector<uint8_t> pixels(1024 * 1024 * 4, 0x55);
    const double before = UsedMB();
    for (int round = 0; round < rounds; ++round) {
        Texture* all[64];
        for (auto*& t : all) {
            t = new Texture{};
            const D3D11_TEXTURE2D_DESC d{ 1024, 1024, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0 };
            const D3D11_SUBRESOURCE_DATA data{ pixels.data(), 4096, 0 };
            if (FAILED(g_device->CreateTexture2D(&d, &data, &t->picture)) || FAILED(g_device->CreateShaderResourceView(t->picture, nullptr, &t->view)))
                ExitProcess(5);
            t->users = 2;
        }
        g_context->Flush();
        if (inUse) for (UINT i = 0; i < 64; ++i) g_context->PSSetShaderResources(i, 1, &all[i]->view);
        for (int user = 0; user < 2; ++user)
            for (auto* t : all) Real<void(void*, Texture*)>(0x100F190)(nullptr, t);
    }
    return UsedMB() - before;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: memoryfix_test <SkyrimSE.exe>"), 2;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (!OpenGraphics()) return puts("no graphics card to test with"), 2;
    Stub(0x15A743C, &Freed);
    const bool original = argc > 2;
    const std::vector<uint8_t> before(g_base + 0x1000, g_base + 0x1000 + 0x17C6000);
    if (!original) {
        uint8_t* place = memoryfix::FindGame(g_base);
        Check(place == g_base + 0x100F1DE && memoryfix::Install(place), "found and changed");
        size_t changed = 0;
        for (size_t i = 0; i < before.size(); ++i) changed += before[i] != g_base[0x1000 + i];
        Check(changed == 2, "only two bytes are different");
        Check(!memoryfix::FindGame(g_base), "a second time it is not recognised");
    }
    const double left = Travel(4, true);
    printf("        1024 MB of textures in use loaded and released, %.0f MB still in memory\n", left);
    Check(original ? left > 900 : left < 100, original ? "the original keeps them" : "they are gone");
    Check(g_freed == 4 * 64, "each texture's own record is freed once, by its last user");
    if (!original) {
        const double rest = Travel(4, false);
        printf("        the same with textures that are not in use: %.0f MB\n", rest);
        Check(rest < 100 && g_freed == 8 * 64, "gone as well");
        Texture empty{};
        empty.users = 1;
        Real<void(void*, Texture*)>(0x100F190)(nullptr, &empty);
        Check(g_freed == 8 * 64 + 1, "a texture without any parts");
        // The original, in a program of its own.
        std::wstring run = L"\"" + std::wstring(argv[0]) + L"\" \"" + argv[1] + L"\" original";
        STARTUPINFOW si{ sizeof(si) };
        PROCESS_INFORMATION pi{};
        DWORD code = 99;
        if (CreateProcessW(nullptr, run.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 60000);
            GetExitCodeProcess(pi.hProcess, &code);
        }
        Check(code == 0, "the original game leaks in the same test");
    }
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
