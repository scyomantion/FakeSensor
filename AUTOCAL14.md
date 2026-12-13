# FakeSensor for JVC Projector Calibration Software 14 (Autocal) v2.0

JVC's Projector Calibration Software 14 v2.0 ("Autocal 14", .NET 4.6.2, 32 bit) cannot use FakeSensor v0.1.4 as it is:

1. **Calling convention.** Autocal imports the Spyder functions with `CallingConvention.Winapi`, i.e. `__stdcall` on x86. FakeSensor v0.1.4 is built with cdecl, so every call leaves the stack misaligned. The original Datacolor DLLs pop their parameters (e.g. `DCX_GetXYZ` ends with `ret 0Ch`).
2. **Sensor selection.** Autocal 14 v2.0 only shows one icon, "Spyder". When it is clicked, Autocal tries three interfaces in this order, each with `Startup → Authorize → UseCalibration`:

   | Attempt | DLL | Exports | USB PID passed to Startup |
   |---|---|---|---|
   | 1 | `dcxmtr.dll` | `DCX_*` (SpyderX) | 2560 (0x0A00) |
   | 2 | `dcx2mtr.dll` | `DCX2_*` (SpyderX2) | 2570 (0x0A0A) |
   | 3 | `dc24mtr.dll` | `DC24_*` (Spyder PRO / Spyder 2024) | 2571 (0x0A0B) |

   **Autocal only continues if the Spyder PRO (`dc24mtr.dll`) connects.** If the SpyderX or SpyderX2 connects, it shows "Can not detect the sensor. Check again." and stops. A fake `dcxmtr.dll` that succeeds therefore *prevents* calibration. Without a Datacolor device the original `dcxmtr.dll` and `dcx2mtr.dll` fail within ~20 ms (error 0x10012), so Autocal quickly gets to the Spyder PRO.

This branch adds stdcall wrappers that are built from the same source either as `dcxmtr.dll` (SpyderX) or as **`dc24mtr.dll` (Spyder PRO, the one to use with Autocal 14 v2.0)**. Every measurement is forwarded to ArgyllCMS `spotread.exe`, as before.

The interface was derived from the P/Invoke declarations Autocal uses and from the observable behaviour of the original DLLs (stack cleanup, return values, error codes). No code of JVC or Datacolor is included.

## Interface

```c
// all __stdcall, undecorated export names; DCX_ for dcxmtr.dll, DC24_ for dc24mtr.dll
uint8_t  DC24_Startup(DC_VendorData_S* pVendorData, uint16_t usbPid);   // pops 8
uint8_t  DC24_Authorize(const char* keycode);                           // pops 4
uint8_t  DC24_UseCalibration(uint64_t type);                            // pops 8 (*)
uint8_t  DC24_GetXYZ(int32_t* pX, int32_t* pY, int32_t* pZ);           // pops 12, XYZ x 1000
void     DC24_Shutdown(void);
uint32_t DC24_GetDetailedError(uint8_t* systemError);                   // pops 4
uint8_t  DC24_ReadAmbientLightLevel(uint16_t* pLux);                    // pops 4
uint8_t  DC24_HasHighBrightness(void);                                  // exported by the original, not used by Autocal

#pragma pack(push, 8)
typedef struct {
    uint16_t DLLVersion;
    uint16_t HardwareVersion;
    char     SerialNumber[8];   // dc24mtr: 8 (struct is 12 bytes); dcxmtr: 9 (14 bytes)
} DC_VendorData_S;
#pragma pack(pop)
```

(*) Autocal passes a 64-bit `ulong`, the original DLLs only pop 4 bytes. The wrapper pops 8 bytes to match the caller. Autocal passes calibration types 0–3 (0 GENERAL, 1 STANDARD_LED, 2 WIDE_LED, 3 GB_LED). The wrapper ignores the type, the spectral correction is done by spotread (`-X file.ccss` or `.ccmx`).

## Changes compared to v0.1.4

- `source/dcxmtr.cpp`: new stdcall wrapper. `-DFS_DC24` builds the Spyder PRO variant. With `FS_NO_DC_EXPORT` the old cdecl `DC_*` functions are not exported, so the DLL only offers `DCX_*` or `DC24_*`.
- Vendor data is filled in (`DLLVersion 0x0100`, `HardwareVersion 0x0100`, serial `FAKE0001` / `FAKE024`).
- Startup only once: a running spotread is reused, an exited one is restarted.
- Shutdown: spotread 3.5.0 asks again after the first `q` ("Hit Esc or Q to give up") and reads the answer line by line. The wrapper sends `q`, waits for the question, then sends `q` plus newline. spotread exits in about 0.5 s instead of being killed. If the DLL is unloaded without Shutdown, a remaining spotread is terminated, so the instrument does not stay busy.
- Error codes as in the original DLLs (names as declared by Autocal):

  | Code | Name | When |
  |---|---|---|
  | `0x10001` | `DC_ERROR_NOT_INITIALIZED` | call without a running spotread (like the original, also for Authorize and UseCalibration) |
  | `0x10002` | `DC_ERROR_INVALID_PARAMETER` | NULL pointer (Startup additionally sets systemError = 1, like the original) |
  | `0x10004` | `DC_ERROR_TRANSMISSION_ERROR` | spotread cannot be started (wrong path, no `command`) |
  | `0x10005` | `DC_ERROR_SHORT_READ` | output without a readable XYZ |
  | `0x10006` | `DC_ERROR_TIMEOUT` | spotread does not become ready |
  | `0x20001` | `DC_WARNING_ALREADY_INITIALIZED` | second Startup; still returns 1, like the original |

  Mapping 0x10004–0x10006 to spotread failures is our choice, the meaning of the names fits.
- `autocal.ini` is looked up next to the DLL first, then next to the EXE.
- `environment=` extends the caller's environment (several entries separated by `;`) instead of replacing it. v0.1.4 replaced it, so spotread was missing `SystemRoot`, `PATH` etc.
- XYZ is **rounded** to 1/1000 (the original truncates). `ReadAmbientLightLevel` returns Y in cd/m² (rounded, limited to 65535) instead of Y x 1000, which overflowed the `ushort`.
- **Log:** always written to `%LOCALAPPDATA%\FakeSensor\debug.log` (fallbacks `%TEMP%\FakeSensor`, `%PUBLIC%\FakeSensor`): one line per call, one line when the DLL is loaded (DLL path, EXE, PID). `debug=1` adds the spotread output. v0.1.4 wrote `debug.log` next to the EXE, which usually fails under `Program Files`. The key code passed to Authorize is never logged.
  Note: applications packaged as MSIX see `%LOCALAPPDATA%` redirected. If you inspect the log from such an application (and the shells it starts), you may see an old or empty copy. Open it from a normal Explorer or PowerShell window.
- `CreateProcess` failures are always logged.

## Install for Autocal 14 v2.0

Autocal 14 is installed under `C:\Program Files (x86)\JVCKENWOOD\Projector Calibration Software 14 v2.0` (admin rights needed).

1. Close Autocal. Rename the original `dc24mtr.dll` to `dc24mtr.dll.orig`.
2. Copy the 32-bit `dc24mtr.dll` from this project into the folder. Leave `dcxmtr.dll`, `dcx2mtr.dll` and `dccmtr.dll` as they are (originals).
3. Put `autocal.ini` next to it, for example:
   ```ini
   [autocal]
   command=C:\ArgyllCMS\bin\spotread.exe -e -c 1 -y n -X "C:\path\to\correction.ccmx"
   environment=ARGYLL_NOT_INTERACTIVE=1
   delay=0
   debug=1
   calibration=0
   zeroFix=1
   ```
   Check `spotread -?` for the instrument number (`-c`). It changes when several instruments are connected.
4. Start Autocal and select "Spyder". It should go on to the screen for sensor position and brightness.

To undo, copy `dc24mtr.dll.orig` back to `dc24mtr.dll`.

## Build

Tested build: **llvm-mingw** (no admin rights needed):

```powershell
.\build-mingw.ps1            # expects C:\Tools\llvm-mingw, use -LlvmMingw <dir> otherwise
```

Output in `build-mingw\`: `dcxmtr.dll`, `dc24mtr.dll`, `fake-spotread.exe` (spotread stand-in), `stackprobe.dll`, `AutocalSensorTest.exe`. The script checks the exported names (no `@N` decoration) and that only system DLLs are imported.

CMake/MSVC: `cmake -A Win32` adds the targets `dcxmtr` and `dc24mtr` (names exported via `source/*.def`). The GitHub workflow builds x64 and Win32. The Win32 DLLs built by the workflow pass `AutocalSensorTest` with the spotread stand-in (stdcall, exports, error codes). The real Autocal run used the MinGW build.

## Test without an instrument

Put an `autocal.ini` next to the DLL under test with `command=` pointing to `build-mingw\fake-spotread.exe` (add `-black` for Y = 0). Then:

```powershell
.\build-mingw\AutocalSensorTest.exe <folder>\dc24mtr.dll 2000
```

The test detects the interface from the exports. Part 1 uses `stackprobe.dll` to measure how many bytes each function pops (stdcall: 4 x parameter DWORDs). Part 2 runs the sequence like Autocal. Exit code 0 = passed. Against FakeSensor v0.1.4, six of seven functions pop 0 bytes, which confirms the cdecl problem.

## Tested with

- JVC DLA-NZ900 (firmware 2.01), Projector Calibration Software 14 v2.0, Windows 11.
- Instrument: X-Rite i1Display Pro OEM (EODIS3) via ArgyllCMS 3.5.0 `spotread`, with a CCMX made against an i1Pro 2.
- Results: sensor detected as "Spyder", **Autocal gamma calibration completed** (log before, 3 x 20 gamma steps, calculation, upload to the projector, log after), 557 readings without error. About 0.7 s per reading on the alignment screen, 5 to 15 s per step during calibration (including Autocal's pattern changes). The result was verified independently over HDMI (gamma target 2.2 reached).
- Not tested: Autocal colour calibration, other projector models, other instruments. The MSVC build was only tested with the spotread stand-in, not with Autocal.
