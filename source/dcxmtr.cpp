// dcxmtr.cpp: SpyderX interface (DCX_*) or, with FS_DC24, Spyder PRO interface (DC24_*)
// for JVC Projector Calibration Software 14 (Autocal) v2.0
//
// Autocal 14 v2.0 only offers "Spyder" and tries SpyderX (dcxmtr.dll, PID 2560),
// SpyderX2 (dcx2mtr.dll, PID 2570) and Spyder PRO (dc24mtr.dll, PID 2571) in this order.
// It only continues with the Spyder PRO; a connected SpyderX ends with "Can not detect
// the sensor". For Autocal v2.0 this file is therefore built with -DFS_DC24 as dc24mtr.dll.
// Both interfaces are identical except for the serial number (9 or 8 chars incl. NUL).
//
// Autocal 14 (.NET 4.6.2, 32 bit) imports these functions with CallingConvention.Winapi,
// i.e. __stdcall on x86. The original Datacolor DLL ends DCX_GetXYZ with "ret 0Ch".
// Export names must be undecorated (MinGW: -Wl,--kill-at, MSVC: .def file).
//
// Built as dcxmtr.dll or dc24mtr.dll with FS_NO_DC_EXPORT: only the seven DCX_* or
// DC24_* functions (plus DC24_HasHighBrightness) are exported.

#include "pch.h"
#include "dccmtr.h"
#include "fslog.h"
#include <stdint.h>

#ifdef FS_DC24
#define FS_FN(n) DC24_##n
#define FS_NAME "DC24"
#define FS_SN_LEN 8              // Spyder PRO: ByValTStr, SizeConst=8
#define FS_SERIAL "FAKE024"      // at most FS_SN_LEN-1 characters
#define FS_VENDOR_SIZE 12
#else
#define FS_FN(n) DCX_##n
#define FS_NAME "DCX"
#define FS_SN_LEN 9              // SpyderX: ByValTStr, SizeConst=9
#define FS_SERIAL "FAKE0001"
#define FS_VENDOR_SIZE 14
#endif

#pragma pack(push, 8)
typedef struct {              // C#: Sequential, Pack=8, CharSet=Ansi
	uint16_t DLLVersion;
	uint16_t HardwareVersion;
	char     SerialNumber[FS_SN_LEN];
} DC_VendorData_S;
#pragma pack(pop)
static_assert(sizeof(DC_VendorData_S) == FS_VENDOR_SIZE, "DC_VendorData_S has the wrong size");
static_assert(sizeof(FS_SERIAL) <= FS_SN_LEN, "serial number too long");

#ifdef _MSC_VER
// MSVC decorates __stdcall exports (_DCX_GetXYZ@12); the names come from dcxmtr.def / dc24mtr.def
#define DCX_API extern "C"
#else
// MinGW: dllexport plus -Wl,--kill-at strips the @N decoration
#define DCX_API extern "C" __declspec(dllexport)
#endif

// Error behaviour as in the original Datacolor DLL, see dccmtr.h

DCX_API uint8_t __stdcall FS_FN(Startup)(DC_VendorData_S* pVendorData, uint16_t usbPid)
{
	fs_log(FS_NAME "_Startup(pVendorData=%p, usbPid=%u)", (void*)pVendorData, usbPid);
	if (!pVendorData) {
		fs::setError(fs::DC_ERROR_INVALID_PARAMETER, 1);   // the original sets systemError = 1
		fs_log(FS_NAME "_Startup -> 0 (pVendorData NULL)");
		return 0;
	}
	bool ok = fs::startup(usbPid);
	if (ok) {
		pVendorData->DLLVersion = 0x0100;
		pVendorData->HardwareVersion = 0x0100;
		memset(pVendorData->SerialNumber, 0, sizeof(pVendorData->SerialNumber));
		memcpy(pVendorData->SerialNumber, FS_SERIAL, sizeof(FS_SERIAL) - 1);
	}
	fs_log(FS_NAME "_Startup -> %d (error 0x%X)", ok, fs::lastError());
	return ok ? 1 : 0;
}

DCX_API uint8_t __stdcall FS_FN(Authorize)(const char* keycode)
{
	// never log the key code (licence key of the calling software)
	if (!fs::isStarted()) {
		fs::setError(fs::DC_ERROR_NOT_INITIALIZED);
		fs_log(FS_NAME "_Authorize -> 0 (not started)");
		return 0;
	}
	fs::setError(fs::ERR_OK);
	fs_log(FS_NAME "_Authorize(keycode=%s) -> 1", keycode ? "<set>" : "NULL");
	return 1;
}

DCX_API uint8_t __stdcall FS_FN(UseCalibration)(uint64_t type)
{
	// Autocal declares ulong (8 bytes), the original only pops 4 bytes (ret 4).
	// We pop 8 bytes to match the caller. Meaning: 0 GENERAL, 1 STANDARD_LED,
	// 2 WIDE_LED, 3 GB_LED. Spectral correction is done by spotread (-X file.ccss/.ccmx).
	if (!fs::isStarted()) {
		fs::setError(fs::DC_ERROR_NOT_INITIALIZED);
		fs_log(FS_NAME "_UseCalibration(type=%llu) -> 0 (not started)", (unsigned long long)type);
		return 0;
	}
	fs_log(FS_NAME "_UseCalibration(type=%llu) -> 1", (unsigned long long)type);
	return 1;
}

DCX_API uint8_t __stdcall FS_FN(GetXYZ)(int32_t* pX, int32_t* pY, int32_t* pZ)
{
	if (!fs::isStarted()) {
		fs::setError(fs::DC_ERROR_NOT_INITIALIZED);
		fs_log(FS_NAME "_GetXYZ -> 0 (not started)");
		return 0;
	}
	if (!pX || !pY || !pZ) {
		fs::setError(fs::DC_ERROR_INVALID_PARAMETER);
		fs_log(FS_NAME "_GetXYZ -> 0 (NULL pointer)");
		return 0;
	}
	int x = 0, y = 0, z = 0;
	bool ok = fs::getXYZ(&x, &y, &z);
	if (ok) {
		*pX = x;
		*pY = y;
		*pZ = z;
	}
	fs_log(FS_NAME "_GetXYZ -> %d (%d %d %d, error 0x%X)", ok, x, y, z, fs::lastError());
	return ok ? 1 : 0;
}

DCX_API void __stdcall FS_FN(Shutdown)(void)
{
	fs_log(FS_NAME "_Shutdown()");
	fs::shutdown();
}

DCX_API uint32_t __stdcall FS_FN(GetDetailedError)(uint8_t* systemError)
{
	uint8_t sys = 0;
	uint32_t err = fs::lastError(&sys);
	if (systemError)
		*systemError = sys;
	fs_log(FS_NAME "_GetDetailedError -> 0x%X (systemError %u)", err, sys);
	return err;
}

DCX_API uint8_t __stdcall FS_FN(ReadAmbientLightLevel)(uint16_t* pLux)
{
	if (!fs::isStarted()) {
		fs::setError(fs::DC_ERROR_NOT_INITIALIZED);
		fs_log(FS_NAME "_ReadAmbientLightLevel -> 0 (not started)");
		return 0;
	}
	if (!pLux) {
		fs::setError(fs::DC_ERROR_INVALID_PARAMETER);
		fs_log(FS_NAME "_ReadAmbientLightLevel -> 0 (NULL pointer)");
		return 0;
	}
	unsigned short lux = 0;
	bool ok = DC_ReadAmbientLightLevel(&lux);
	if (ok)
		*pLux = lux;
	fs_log(FS_NAME "_ReadAmbientLightLevel -> %d (lux=%u)", ok, lux);
	return ok ? 1 : 0;
}

#ifdef FS_DC24
// The original dc24mtr.dll also exports DC24_HasHighBrightness (no parameters, plain "ret").
// Autocal does not import it; for completeness: no high-brightness mode.
DCX_API uint8_t __stdcall DC24_HasHighBrightness(void)
{
	fs_log("DC24_HasHighBrightness() -> 0");
	return 0;
}
#endif
