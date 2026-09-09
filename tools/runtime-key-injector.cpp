#include <windows.h>

#include <cstdlib>
#include <cstring>

namespace
{
HWND g_window = nullptr;

BOOL CALLBACK FindGameWindow(HWND window, LPARAM)
{
    char title[256]{};
    GetWindowTextA(window, title, sizeof(title));
    if (std::strstr(title, "Need for Speed") != nullptr)
    {
        g_window = window;
        return FALSE;
    }
    return TRUE;
}
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        return 2;
    }
    const WORD key = static_cast<WORD>(std::strtoul(argv[1], nullptr, 0));
    EnumWindows(&FindGameWindow, 0);
    if (!g_window)
    {
        return 3;
    }
    ShowWindow(g_window, SW_RESTORE);
    SetForegroundWindow(g_window);
    Sleep(150);
    INPUT input[2]{};
    input[0].type = INPUT_KEYBOARD;
    input[0].ki.wVk = key;
    input[1] = input[0];
    input[1].ki.dwFlags = KEYEVENTF_KEYUP;
    return SendInput(2, input, sizeof(INPUT)) == 2 ? 0 : 1;
}
