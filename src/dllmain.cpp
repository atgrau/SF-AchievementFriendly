#include "pch.h"
#include "sfaf.h"

// Starfield loads this DLL in place of vcruntime140_1.dll, so every function of the real
// one is forwarded to the copy in System32 (GLOBALROOT avoids picking ourselves up again).
#define FORWARD_TO_SYSTEM_VCRUNTIME(function) \
    "/EXPORT:" function "=\\\\.\\GLOBALROOT\\SystemRoot\\System32\\vcruntime140_1.dll." function

#pragma comment(linker, FORWARD_TO_SYSTEM_VCRUNTIME("__CxxFrameHandler4"))
#pragma comment(linker, FORWARD_TO_SYSTEM_VCRUNTIME("__NLG_Dispatch2"))
#pragma comment(linker, FORWARD_TO_SYSTEM_VCRUNTIME("__NLG_Return2"))

BOOL APIENTRY DllMain(HMODULE, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
        sfaf::start();

    return TRUE;
}
