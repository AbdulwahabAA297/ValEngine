#include "trainer/valorant_guard.h"
#include <initializer_list>
#include <windows.h>
#include <tlhelp32.h>

bool trainer::valorantIsOpen() {
    const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (all == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W p{};
    p.dwSize = sizeof p;
    bool found = false;
    for (BOOL more = Process32FirstW(all, &p); more && !found; more = Process32NextW(all, &p))
        for (const wchar_t* name : {L"VALORANT.exe", L"VALORANT-Win64-Shipping.exe"}) found |= lstrcmpiW(p.szExeFile, name) == 0;
    CloseHandle(all);
    return found;
}
