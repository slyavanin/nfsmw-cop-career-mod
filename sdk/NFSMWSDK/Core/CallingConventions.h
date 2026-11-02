#pragma once

#if defined(__GNUC__)
#define NFSMW_CDECL __attribute__((cdecl))
#define NFSMW_THISCALL __attribute__((thiscall))
#define NFSMW_FASTCALL __attribute__((fastcall))
#else
#define NFSMW_CDECL __cdecl
#define NFSMW_THISCALL __thiscall
#define NFSMW_FASTCALL __fastcall
#endif
