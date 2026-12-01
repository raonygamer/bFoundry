#include "runtime/mods/import/PackageImporter.hpp"
#include "runtime/mods/lifecycle/ModManager.hpp"
#include <stdexcept>
#include <windows.h>

// commdlg.h uses the window handles declared by windows.h.
#include <commdlg.h>

namespace mods
{
    std::filesystem::path choosePackage()
    {
        wchar_t path[32768]{};
        OPENFILENAMEW dialog{ sizeof(dialog) };
        dialog.hwndOwner = static_cast<HWND>(host().Window());
        dialog.lpstrTitle = L"Import Blackout mods";
        dialog.lpstrFilter = L"Blackout packages (*.bmod, *.bpack)\0*.bmod;*.bpack\0";
        dialog.lpstrFile = path;
        dialog.nMaxFile = DWORD(std::size(path));
        dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
        if (GetOpenFileNameW(&dialog))
            return path;
        if (CommDlgExtendedError())
            throw std::runtime_error("Could not open package picker");
        return {};
    }
}
