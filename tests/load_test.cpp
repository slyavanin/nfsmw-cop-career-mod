#include <windows.h>

int main(int argc, char** argv) {
    if (argc != 2) return 2;

    HMODULE plugin = LoadLibraryA(argv[1]);
    if (!plugin) return 3;

    // Allow the ASI initialization worker to reach its signature check.
    Sleep(3000);
    FreeLibrary(plugin);
    return 0;
}
