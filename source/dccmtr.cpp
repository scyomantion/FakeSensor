#include "pch.h"
#include "dccmtr.h"
#include "Process.h"
#include "fslog.h"
#include <math.h>

static Process *p = NULL;
static int delay = 0;
static bool zeroFix = false;
static unsigned int g_lastError = fs::ERR_OK;
static unsigned char g_systemError = 0;
static unsigned int g_startError = fs::DC_ERROR_TIMEOUT; // reason if startProcess() fails
static recursive_mutex g_apiMutex;   // Autocal may call from different threads

// Environment for spotread: the parent's environment, extended or overridden by
// "environment=" from the ini (separate several entries with ';').
// v0.1.4 replaced the whole environment (SystemRoot, PATH etc. were missing then).
static string buildEnvironment(const string& extra)
{
	vector<string> vars;
	LPCH envBlock = GetEnvironmentStringsA();
	if (envBlock) {
		for (LPCH s = envBlock; *s; s += strlen(s) + 1)
			vars.push_back(s);
		FreeEnvironmentStringsA(envBlock);
	}

	size_t start = 0;
	while (start < extra.size()) {
		size_t end = extra.find(';', start);
		if (end == string::npos)
			end = extra.size();
		string item = extra.substr(start, end - start);
		start = end + 1;
		size_t eq = item.find('=');
		if (item.empty() || eq == string::npos || eq == 0)
			continue;
		string name = item.substr(0, eq + 1);
		bool replaced = false;
		for (auto& v : vars) {
			if (v.size() >= name.size() && _strnicmp(v.c_str(), name.c_str(), name.size()) == 0) {
				v = item;
				replaced = true;
				break;
			}
		}
		if (!replaced)
			vars.push_back(item);
	}

	string block;
	for (auto& v : vars) {
		block += v;
		block.push_back('\0');
	}
	// Process::start() appends the terminating \0
	return block;
}

static bool fail(unsigned int err)
{
	g_lastError = err;
	g_systemError = 0;
	return false;
}

static bool startProcess()
{
	g_startError = fs::DC_ERROR_TIMEOUT;
	string ini = fs_iniPath();
	char command[1024] = { 0 }, environment[1024] = { 0 };
	bool debug, calibration;
	GetPrivateProfileStringA("autocal", "command", "", command, sizeof(command) - 1, ini.c_str());
	GetPrivateProfileStringA("autocal", "environment", "", environment, sizeof(environment) - 2, ini.c_str());
	delay = GetPrivateProfileIntA("autocal", "delay", 0, ini.c_str());
	zeroFix = (GetPrivateProfileIntA("autocal", "zerofix", 0, ini.c_str()) > 0);
	debug = GetPrivateProfileIntA("autocal", "debug", 0, ini.c_str()) != 0;
	calibration = GetPrivateProfileIntA("autocal", "calibration", 0, ini.c_str()) != 0;

	fs_log("ini=%s command=\"%s\" delay=%d zeroFix=%d debug=%d calibration=%d",
		ini.c_str(), command, delay, zeroFix, debug, calibration);
	if (!command[0]) {
		fs_log("no command in the ini");
		g_startError = fs::DC_ERROR_TRANSMISSION_ERROR;
		return false;
	}
	string env = buildEnvironment(environment);
	string cmd = command;

	if(calibration) {
		p = new Process(cmd + " -O", env, debug);
		if(!p->start()) {
		g_startError = fs::DC_ERROR_TRANSMISSION_ERROR;
			delete p;
			p = NULL;
			return false;
		}

		int res = p->waitForAnyOutput({"Hit ESC or Q to exit", "Spot read needs a calibration"}, 30);
		if(res == -1) {
			delete p;
			p = NULL;
			return false;
		}

		if(res == 1) {
			if(!p->waitForOutput("or hit Esc or Q to abort", 30)) {
				delete p;
				p = NULL;
				return false;
			}

			string message = p->output();
			size_t pos1 = message.find("before continuing");
			if(pos1 == message.npos) {
				delete p;
				p = NULL;
				return false;
			}
			pos1 += 18;
			while(pos1 < message.size() && message[pos1] == '\n')
				pos1++;
			size_t pos2 = message.find("and then hit any key");
			if(pos2 == message.npos) {
				delete p;
				p = NULL;
				return false;
			}
			while(message[pos2] != ',' && pos2 > pos1)
				pos2--;

			message = message.substr(pos1, pos2-pos1);
			MessageBoxA(0, message.c_str(), "Message from ArgyllCMS", MB_OK | MB_ICONWARNING);
			p->clearOutput();

			for(int i = 0; i < 3; i++) {
				p->writeInput(" ");
				this_thread::sleep_for(chrono::seconds(1));
			}

			if(!p->waitForOutput("Hit ESC or Q to exit", 30)) {
				delete p;
				p = NULL;
				return false;
			}
		}
		// end the calibration instance cleanly before the measuring instance starts
		p->writeInput("q");
		p->waitForExit(3000);
		delete p;
		p = NULL;
		cmd += " -N";
	}

	p = new Process(cmd, env, debug);
	if (!p->start()) {
		g_startError = fs::DC_ERROR_TRANSMISSION_ERROR;
		delete p;
		p = NULL;
		return false;
	}

	if(!p->waitForOutput("Hit ESC or Q to exit", 30)) {
		delete p;
		p = NULL;
		return false;
	}
	return true;
}

bool fs::startup(unsigned short usbPid)
{
	lock_guard<recursive_mutex> lock(g_apiMutex);
	// start only once: reuse a running spotread
	if (p && p->running()) {
		// like the original: a second Startup returns 1 and sets the warning ALREADY_INITIALIZED
		fs_log("startup(pid=%u): spotread already running, reused", usbPid);
		setError(DC_WARNING_ALREADY_INITIALIZED);
		return true;
	}
	if (p) {
		fs_log("startup(pid=%u): previous spotread process has exited, restarting", usbPid);
		delete p;
		p = NULL;
	}
	if (!startProcess()) {
		fs_log("startup(pid=%u): ERROR starting spotread", usbPid);
		return fail(g_startError);
	}
	fs_log("startup(pid=%u): spotread ready", usbPid);
	setError(ERR_OK);
	return true;
}

bool fs::getXYZ(int* pX, int* pY, int* pZ)
{
	lock_guard<recursive_mutex> lock(g_apiMutex);
	if (!p || !p->running()) {
		fs_log("getXYZ: spotread is not running");
		return fail(DC_ERROR_NOT_INITIALIZED);
	}

	if(delay) {
		this_thread::sleep_for(chrono::seconds(delay));
	}

	p->clearOutput();
	p->writeInput(" ");
	if(!p->waitForOutput("Hit ESC or Q to exit", 60)) {
		fs_log("getXYZ: no prompt after the reading");
		return fail(DC_ERROR_TIMEOUT);
	}

	string processdata = p->output();
	size_t pos = processdata.find("Result is XYZ: ");
	if (pos == processdata.npos) {
		size_t f = processdata.find("Spot read failed");
		if (f != processdata.npos) {
			// reason plus the following line, e.g. "... wrong position (Ambient filter should be removed)"
			size_t e = processdata.find('\n', f);
			size_t e2 = (e == processdata.npos) ? e : processdata.find('\n', e + 1);
			string reason = processdata.substr(f, e2 == processdata.npos ? string::npos : e2 - f);
			for (auto& c : reason) if (c == '\n' || c == '\r') c = ' ';
			fs_log("getXYZ: spotread reports: %s", reason.c_str());
		}
		else {
			fs_log("getXYZ: no \"Result is XYZ\" in the output");
		}
		return fail(DC_ERROR_SHORT_READ);
	}

	double x, y, z;
	if (sscanf(processdata.c_str() + pos + 15, "%lf %lf %lf", &x, &y, &z) != 3) {
		fs_log("getXYZ: XYZ not readable");
		return fail(DC_ERROR_SHORT_READ);
	}
	int ix = static_cast<int>(lround(x * 1000.0));
	int iy = static_cast<int>(lround(y * 1000.0));
	int iz = static_cast<int>(lround(z * 1000.0));

	// It happens that a reading of Zero is processed as a failed reading,
	// this prevents it
	if(iy == 0 && zeroFix) {
		iy = 1;
	}
	if (pX) *pX = ix;
	if (pY) *pY = iy;
	if (pZ) *pZ = iz;
	fs_log("getXYZ: X=%.6f Y=%.6f Z=%.6f -> %d %d %d", x, y, z, ix, iy, iz);
	setError(ERR_OK);
	return true;
}

void fs::shutdown()
{
	lock_guard<recursive_mutex> lock(g_apiMutex);
	if (!p) {
		fs_log("shutdown: no process");
		return;
	}

	// spotread (3.5.0, tested with an i1d3) asks again after the first q
	// ("Hit Esc or Q to give up") and reads that answer line by line, discarding
	// characters typed before. So: q, wait for the question, then "q\n".
	p->clearOutput();
	p->writeInput("q");
	bool exited = p->waitForExit(300);
	if (!exited) {
		p->waitForOutput("give up", 3);
		for (int i = 0; i < 3 && !exited; i++) {
			p->writeInput("q\n");
			exited = p->waitForExit(1500);
		}
	}
	fs_log("shutdown: spotread %s", exited ? "exited" : "does not respond, terminated");

	delete p;
	p = NULL;
}

unsigned int fs::lastError(unsigned char* systemError)
{
	if (systemError)
		*systemError = g_systemError;
	return g_lastError;
}

void fs::setError(unsigned int err, unsigned char systemError)
{
	g_lastError = err;
	g_systemError = systemError;
}

bool fs::isStarted()
{
	lock_guard<recursive_mutex> lock(g_apiMutex);
	return p && p->running();
}

void fs::killChild()
{
	if (p)
		p->kill();
}

// ---- original interface DC_* (cdecl, used by sensortest and older software) ----

bool DC_Startup(int* pVendor, unsigned short usb)
{
	(void)pVendor;
	return fs::startup(usb);
}

bool DC_Authorize(int* key, int includeDatacolor)
{
	(void)key; (void)includeDatacolor;
	return true;
}

bool DC_UseCalibration(unsigned long type)
{
	(void)type;
	return true;
}

bool DC_GetXYZ(unsigned short frames, int* pX, int* pY, int* pZ)
{
	(void)frames;
	return fs::getXYZ(pX, pY, pZ);
}

void DC_Shutdown()
{
	fs::shutdown();
}

unsigned int DC_GetDetailedError(char* error)
{
	return fs::lastError(reinterpret_cast<unsigned char*>(error));
}

bool DC_ReadAmbientLightLevel(unsigned short* pLux)
{
	int x, y, z;
	if (fs::getXYZ(&x, &y, &z)) {
		int lux = (y + 500) / 1000;
		if (pLux)
			*pLux = static_cast<unsigned short>(lux < 0 ? 0 : (lux > 65535 ? 65535 : lux));
		return true;
	}
	return false;
}

bool DC_WriteAmbientLightControlRegVal(char val)
{
	(void)val;
	return true;
}

bool DC_SetLED(char mode, unsigned short rate)
{
	(void)mode; (void)rate;
	return true;
}
