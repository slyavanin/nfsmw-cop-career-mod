#pragma once

#if defined(__GNUC__)
#define CPA_CDECL __attribute__((cdecl))
#define CPA_THISCALL __attribute__((thiscall))
#else
#define CPA_CDECL __cdecl
#define CPA_THISCALL __thiscall
#endif
