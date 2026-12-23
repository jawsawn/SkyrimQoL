// Maps the real SkyrimSE.exe into memory (without starting it), so a test can run the game's own code.
#pragma once
#include "../src/find.h"

inline int g_failures = 0;
inline void Check(bool ok, const char* what) {
    printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failures;
}

inline uint8_t* g_base = nullptr;
// The game's code looks up per-thread data in the first thread storage block, which here is the test's own.
inline thread_local volatile char g_threadData[0x8000];
inline bool MapImage(const wchar_t* path) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    std::vector<uint8_t> d(GetFileSize(f, nullptr));
    DWORD got;
    ReadFile(f, d.data(), static_cast<DWORD>(d.size()), &got, nullptr);
    CloseHandle(f);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(d.data() + reinterpret_cast<IMAGE_DOS_HEADER*>(d.data())->e_lfanew);
    auto* base = static_cast<uint8_t*>(VirtualAlloc(nullptr, nt->OptionalHeader.SizeOfImage, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    memcpy(base, d.data(), nt->OptionalHeader.SizeOfHeaders);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        memcpy(base + sec[i].VirtualAddress, d.data() + sec[i].PointerToRawData, std::min(sec[i].SizeOfRawData, sec[i].Misc.VirtualSize));
    // Adjust absolute addresses to where the image ended up, as Windows does.
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    const uint64_t delta = reinterpret_cast<uint64_t>(base) - nt->OptionalHeader.ImageBase;
    for (DWORD at = 0; at < dir.Size;) {
        auto* block = reinterpret_cast<IMAGE_BASE_RELOCATION*>(base + dir.VirtualAddress + at);
        if (!block->SizeOfBlock) break;
        auto* entries = reinterpret_cast<WORD*>(block + 1);
        for (size_t i = 0; i < (block->SizeOfBlock - sizeof(*block)) / 2; ++i)
            if (entries[i] >> 12 == IMAGE_REL_BASED_DIR64) At<uint64_t>(base + block->VirtualAddress, entries[i] & 0xFFF) += delta;
        at += block->SizeOfBlock;
    }
    g_base = base;
    g_threadData[0] = 0;  // reserves the memory the game reads for each thread; without it, random values decide what runs
    AddVectoredExceptionHandler(1, [](EXCEPTION_POINTERS* e) -> LONG {  // says where the game's code crashed
        const auto rva = [](DWORD64 p) { return static_cast<long long>(p - reinterpret_cast<DWORD64>(g_base)); };
        if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
        printf("CRASH at %llX, from", rva(e->ContextRecord->Rip));
        for (DWORD64 *s = reinterpret_cast<DWORD64*>(e->ContextRecord->Rsp), n = 0, i = 0; i < 400 && n < 6; ++i)
            if (rva(s[i]) > 0x1000 && rva(s[i]) < 0x17C8000) { printf(" %llX", rva(s[i])); ++n; }
        printf("\n");
        ExitProcess(3);
    });
    return true;
}

template <class F> void Stub(uint32_t rva, F* fn) {  // mov rax, fn / jmp rax
    uint8_t* at = g_base + rva;
    at[0] = 0x48; at[1] = 0xB8; memcpy(at + 2, &fn, 8); at[10] = 0xFF; at[11] = 0xE0;
}
template <class F> F* Real(uint32_t rva) { return reinterpret_cast<F*>(g_base + rva); }

