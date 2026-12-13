// dllmain.cpp : Definiert den Einstiegspunkt für die DLL-Anwendung.
#include "pch.h"
#include "dccmtr.h"
#include "fslog.h"

BOOL APIENTRY DllMain( HMODULE hModule,
                       DWORD  ul_reason_for_call,
                       LPVOID lpReserved
                     )
{
    (void)hModule; (void)lpReserved;
    switch (ul_reason_for_call)
    {
    case DLL_PROCESS_ATTACH:
        // Records that and by whom the DLL was loaded.
        // Kernel32 and CRT file functions only, no thread or process creation.
        fs_logAttach();
        break;
    case DLL_THREAD_ATTACH:
    case DLL_THREAD_DETACH:
        break;
    case DLL_PROCESS_DETACH:
        // If the caller exits without Shutdown, do not leave spotread orphaned
        // (it would keep the instrument busy). TerminateProcess only, no join (loader lock).
        fs::killChild();
        break;
    }
    return TRUE;
}

