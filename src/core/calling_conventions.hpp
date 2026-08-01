#pragma once

#if defined(__GNUC__)
#define CPA_CDECL __attribute__((cdecl))
#define CPA_THISCALL __attribute__((thiscall))
#define CPA_FASTCALL __attribute__((fastcall))
#else
#define CPA_CDECL __cdecl
#define CPA_THISCALL __thiscall
#define CPA_FASTCALL __fastcall
#endif
