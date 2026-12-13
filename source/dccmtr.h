#pragma once

// DC_API: when building dcxmtr.dll / dc24mtr.dll (FS_NO_DC_EXPORT) the DC_* functions
// are not exported; the DLL then only offers the stdcall wrapper (DCX_* / DC24_*).
#ifdef FS_NO_DC_EXPORT
#define DC_API
#else
#define DC_API __declspec(dllexport)
#endif

extern "C" {
	DC_API bool DC_Startup(int* pVendor, unsigned short usb);
	DC_API bool DC_Authorize(int* key, int includeDatacolor);
	DC_API bool DC_UseCalibration(unsigned long type);
	DC_API bool DC_GetXYZ(unsigned short frames, int* pX, int* pY, int* pZ);
	DC_API void DC_Shutdown();
	DC_API unsigned int DC_GetDetailedError(char* error);
	DC_API bool DC_ReadAmbientLightLevel(unsigned short* pLux);
	DC_API bool DC_WriteAmbientLightControlRegVal(char val);
	DC_API bool DC_SetLED(char mode, unsigned short rate);
}

// Internal logic shared by DC_* and DCX_* / DC24_*
namespace fs {
	// Datacolor error codes (constants DC_ERROR_* as declared by Autocal's Sensor_Library.dll;
	// usage follows the behaviour of the original dcxmtr.dll)
	const unsigned int ERR_OK = 0;
	const unsigned int DC_ERROR_NOT_INITIALIZED = 0x10001;     // call without a successful Startup
	const unsigned int DC_ERROR_INVALID_PARAMETER = 0x10002;   // NULL pointer
	const unsigned int DC_ERROR_TRANSMISSION_ERROR = 0x10004;  // here: spotread could not be started
	const unsigned int DC_ERROR_SHORT_READ = 0x10005;          // here: output without a readable XYZ
	const unsigned int DC_ERROR_TIMEOUT = 0x10006;             // here: spotread did not become ready
	const unsigned int DC_WARNING_ALREADY_INITIALIZED = 0x20001; // second Startup (the original still returns 1)

	bool startup(unsigned short usbPid);
	bool getXYZ(int* pX, int* pY, int* pZ);
	bool isStarted();
	void setError(unsigned int err, unsigned char systemError = 0);
	void shutdown();
	unsigned int lastError(unsigned char* systemError = nullptr);
	void killChild();   // DllMain only: terminate the child process without join
}
