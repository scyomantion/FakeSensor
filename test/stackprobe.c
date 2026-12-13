/* stackprobe.dll: calls a function with three pushed DWORDs and measures
 * how many bytes the callee pops from the stack.
 *   Return value = bytes still on the stack after the call.
 *   stdcall with n DWORD parameters: 12 - 4*n.  cdecl: always 12.
 * ESP is restored afterwards in any case, so the test itself stays stable.
 * x86 (i686) only. */
#include <stdint.h>

__declspec(dllexport) int __stdcall Probe3(void* fn, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t* ret)
{
	uint32_t r = a3, before, after;
	__asm__ volatile(
		"movl %%esp, %%esi\n\t"
		"pushl %%eax\n\t"      /* a3 */
		"pushl %%edx\n\t"      /* a2 */
		"pushl %%ecx\n\t"      /* a1 = first parameter */
		"call *%%ebx\n\t"
		"movl %%esp, %%edi\n\t"
		"movl %%esi, %%esp\n\t"
		: "+a"(r), "+c"(a1), "+d"(a2), "=S"(before), "=D"(after)
		: "b"(fn)
		: "memory", "cc");
	if (ret)
		*ret = r;
	return (int)(before - after);
}
