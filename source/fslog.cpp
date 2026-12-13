#include "pch.h"
#include "fslog.h"
#include <stdarg.h>

static mutex g_logMutex;

static string dirOf(const char* path)
{
	string s(path);
	size_t pos = s.find_last_of('\\');
	if (pos == string::npos)
		return string();
	return s.substr(0, pos + 1);
}

string fs_moduleDir()
{
	HMODULE mod = NULL;
	char path[MAX_PATH] = { 0 };
	if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		reinterpret_cast<LPCSTR>(&fs_moduleDir), &mod)) {
		GetModuleFileNameA(mod, path, sizeof(path));
	}
	return dirOf(path);
}

string fs_exeDir()
{
	char path[MAX_PATH] = { 0 };
	GetModuleFileNameA(NULL, path, sizeof(path));
	return dirOf(path);
}

static bool fileExists(const string& path)
{
	DWORD attr = GetFileAttributesA(path.c_str());
	return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

string fs_iniPath()
{
	string dll = fs_moduleDir() + "autocal.ini";
	if (fileExists(dll))
		return dll;
	return fs_exeDir() + "autocal.ini";
}

// Log directory: %LOCALAPPDATA%\FakeSensor, else %TEMP%\FakeSensor, else %PUBLIC%\FakeSensor.
// A candidate only counts if the file can actually be opened there.
static string logPath()
{
	const char* vars[] = { "LOCALAPPDATA", "TEMP", "PUBLIC" };
	for (const char* var : vars) {
		char base[MAX_PATH] = { 0 };
		DWORD n = GetEnvironmentVariableA(var, base, sizeof(base));
		if (n == 0 || n >= sizeof(base))
			continue;
		string dir = string(base) + "\\FakeSensor";
		CreateDirectoryA(dir.c_str(), NULL);
		string path = dir + "\\debug.log";
		FILE* f = fopen(path.c_str(), "a");
		if (f) {
			fclose(f);
			return path;
		}
	}
	return "C:\\Users\\Public\\FakeSensor-debug.log";
}

void fs_logAttach()
{
	char exe[MAX_PATH] = { 0 }, dll[MAX_PATH] = { 0 }, lad[MAX_PATH] = { 0 };
	GetModuleFileNameA(NULL, exe, sizeof(exe));
	HMODULE mod = NULL;
	if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		reinterpret_cast<LPCSTR>(&fs_logAttach), &mod))
		GetModuleFileNameA(mod, dll, sizeof(dll));
	DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", lad, sizeof(lad));
	fs_log("loaded: dll=%s exe=%s pid=%lu LOCALAPPDATA=%s", dll, exe, GetCurrentProcessId(), n ? lad : "<missing>");
}

void fs_log(const char* format, ...)
{
	lock_guard<mutex> lock(g_logMutex);
	static string path = logPath();

	FILE* file = fopen(path.c_str(), "a");
	if (!file)
		return;

	SYSTEMTIME st;
	GetLocalTime(&st);
	fprintf(file, "%04d-%02d-%02d %02d:%02d:%02d.%03d [%lu] ", st.wYear, st.wMonth, st.wDay,
		st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, GetCurrentThreadId());

	va_list args;
	va_start(args, format);
	vfprintf(file, format, args);
	va_end(args);

	fputs("\n", file);
	fclose(file);
}
