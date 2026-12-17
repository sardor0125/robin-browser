// Robin ishga tushirgichi (faqat Windows).
//
// Paketning eng ustida faqat shu kichik Robin.exe va «dastur» papkasi turadi.
// Bu fayl hech qanday Qt kutubxonasiga bog'liq emas: u faqat «dastur\Robin.exe» ni
// xuddi shu buyruq qatori argumentlari bilan ochadi va darhol yopiladi.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>

namespace {

std::wstring exeDir()
{
    std::wstring buf(32768, L'\0');
    const DWORD n = GetModuleFileNameW(nullptr, buf.data(), DWORD(buf.size()));
    buf.resize(n);
    const size_t slash = buf.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring(L".") : buf.substr(0, slash);
}

// Buyruq qatoridan birinchi so'zni (dastur nomini) olib tashlaydi, qolgan argumentlar o'zgarmaydi.
std::wstring restOfCommandLine()
{
    const wchar_t* p = GetCommandLineW();
    if (*p == L'"') {
        ++p;
        while (*p && *p != L'"') {
            ++p;
        }
        if (*p == L'"') {
            ++p;
        }
    } else {
        while (*p && *p != L' ' && *p != L'\t') {
            ++p;
        }
    }
    return std::wstring(p);
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    const std::wstring target = exeDir() + L"\\dastur\\Robin.exe";
    std::wstring cmd = L"\"" + target + L"\"" + restOfCommandLine();

    STARTUPINFOW si{};
    GetStartupInfoW(&si);
    si.cb = sizeof(si);
    si.lpReserved = nullptr;
    si.lpTitle = nullptr;
    PROCESS_INFORMATION pi{};

    AllowSetForegroundWindow(ASFW_ANY);
    if (!CreateProcessW(target.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        MessageBoxW(nullptr,
                    L"Robin ochilmadi: \"dastur\" papkasi topilmadi.\n\n"
                    L"Zip faylni to'liq oching (\"Extract all\") va Robin.exe ni o'sha papkadan ishga tushiring.",
                    L"Robin", MB_OK | MB_ICONERROR);
        return 1;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
