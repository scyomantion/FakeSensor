#pragma once
// Shared log and path helpers

#include <string>

// Directory of this DLL or of the EXE, each with a trailing backslash
std::string fs_moduleDir();
std::string fs_exeDir();

// Path of autocal.ini: next to the DLL first, then next to the EXE
std::string fs_iniPath();

// Log line when the DLL is loaded (DLL_PROCESS_ATTACH): DLL path, EXE, PID, LOCALAPPDATA
void fs_logAttach();

// Writes one line to %LOCALAPPDATA%\FakeSensor\debug.log (always, independent of debug=)
void fs_log(const char* format, ...)
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(printf, 1, 2)))
#endif
    ;
