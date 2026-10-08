#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cwctype>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iomanip>
#include <limits>
#include <unordered_map>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include "fng_document.hpp"
#include "texture_cache.hpp"

namespace
{
using cpa::tools::fng::CDocument;
using cpa::tools::fng::CTextureCache;

constexpr wchar_t kWindowClass[] = L"CopPlayerFngEditor";
constexpr wchar_t kPreviewClass[] = L"CopPlayerFngPreview";

enum EControlId : int
{
    IdOpen = 100,
    IdSave,
    IdSaveAs,
    IdClone,
    IdDelete,
    IdFilter,
    IdObjectList,
    IdApply,
    IdHashName,
    IdComputeHash,
    IdPreview,
    IdPreviewAll,
    IdToggleProperties,
    IdTextures,
    IdStatus,
    IdHash = 200,
    IdObjectId,
    IdParent,
    IdType,
    IdText,
    IdLanguageHash,
    IdObjectFlags,
    IdLayer,
    IdX,
    IdY,
    IdZ,
    IdWidth,
    IdHeight,
    IdTextWidth,
    IdAlignment,
    IdRed,
    IdGreen,
    IdBlue,
    IdAlpha
};

struct SField
{
    int nId;
    const wchar_t* wszLabel;
    HWND hLabel = nullptr;
    HWND hEdit = nullptr;
};

struct SSceneItem
{
    std::size_t nObject = 0;
    std::uint32_t nType = 0;
    std::uint32_t nHash = 0;
    float fX = 0.0f;
    float fY = 0.0f;
    float fDepth = 0.0f;
    float fScaleX = 1.0f;
    float fScaleY = 1.0f;
    float fWidth = 0.0f;
    float fHeight = 0.0f;
    std::uint32_t nRed = 255;
    std::uint32_t nGreen = 255;
    std::uint32_t nBlue = 255;
    std::uint32_t nAlpha = 255;
    std::uint32_t nAlignment = 0;
    std::wstring wszLabel;
};

struct SPreviewTransform
{
    RECT canvas{};
    float fScale = 1.0f;
};

const wchar_t* TypeName(std::uint32_t type)
{
    // The mapping is recovered from the native descriptor builder at
    // speed.exe 0x005BF940..0x005BFEF8.
    switch (type)
    {
    case 1:
        return L"Image";
    case 2:
        return L"String";
    case 3:
        return L"Model";
    case 4:
        return L"List";
    case 5:
        return L"Group";
    case 6:
        return L"Code List";
    case 7:
        return L"Movie";
    case 8:
        return L"Effect";
    case 9:
        return L"Anim Image";
    case 10:
        return L"CBV Image";
    case 11:
        return L"Simple Image";
    case 12:
        return L"MultiImage";
    default:
        return L"Unknown";
    }
}

std::wstring Widen(const std::string& text)
{
    if (text.empty())
    {
        return {};
    }
    const int count = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (count <= 0)
    {
        return std::wstring(text.begin(), text.end());
    }
    std::wstring result(static_cast<std::size_t>(count), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), count);
    return result;
}

std::wstring Hex(std::uint32_t value)
{
    std::wostringstream stream;
    stream << L"0x" << std::uppercase << std::hex << std::setw(8) << std::setfill(L'0') << value;
    return stream.str();
}

std::wstring FloatText(float value)
{
    std::wostringstream stream;
    stream << std::fixed << std::setprecision(3) << value;
    return stream.str();
}

std::wstring WindowText(HWND window)
{
    const int count = GetWindowTextLengthW(window);
    std::wstring result(static_cast<std::size_t>(count) + 1u, L'\0');
    if (count)
    {
        GetWindowTextW(window, result.data(), count + 1);
    }
    result.resize(static_cast<std::size_t>(count));
    return result;
}

bool ParseU32(HWND edit, std::uint32_t& value)
{
    const std::wstring text = WindowText(edit);
    if (text.empty())
    {
        return false;
    }
    wchar_t* end = nullptr;
    errno = 0;
    const unsigned long parsed = std::wcstoul(text.c_str(), &end, 0);
    if (errno || end == text.c_str() || *end || parsed > std::numeric_limits<std::uint32_t>::max())
    {
        return false;
    }
    value = static_cast<std::uint32_t>(parsed);
    return true;
}

bool ParseFloat(HWND edit, float& value)
{
    const std::wstring text = WindowText(edit);
    if (text.empty())
    {
        return false;
    }
    wchar_t* end = nullptr;
    errno = 0;
    const float parsed = std::wcstof(text.c_str(), &end);
    if (errno || end == text.c_str() || *end || !std::isfinite(parsed))
    {
        return false;
    }
    value = parsed;
    return true;
}

class CEditorWindow final
{
public:
    bool Create(HINSTANCE instance, int show)
    {
        m_instance = instance;
        WNDCLASSEXW preview{};
        preview.cbSize = sizeof(preview);
        preview.hInstance = instance;
        preview.lpfnWndProc = &PreviewProc;
        preview.lpszClassName = kPreviewClass;
        preview.hCursor = LoadCursorW(nullptr, IDC_CROSS);
        preview.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        RegisterClassExW(&preview);

        WNDCLASSEXW cls{};
        cls.cbSize = sizeof(cls);
        cls.hInstance = instance;
        cls.lpfnWndProc = &WindowProc;
        cls.lpszClassName = kWindowClass;
        cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        cls.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        cls.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
        if (!RegisterClassExW(&cls))
        {
            return false;
        }

        m_window = CreateWindowExW(
            0,
            kWindowClass,
            L"CopPlayer FNG Editor",
            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            1280,
            820,
            nullptr,
            nullptr,
            instance,
            this
        );
        if (!m_window)
        {
            return false;
        }
        ShowWindow(m_window, show);
        UpdateWindow(m_window);
        return true;
    }

    HWND Window() const
    {
        return m_window;
    }

    bool OpenInitial(const std::filesystem::path& path)
    {
        if (path.empty())
        {
            return true;
        }
        return OpenPath(path);
    }

private:
    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        auto* self = reinterpret_cast<CEditorWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (message == WM_NCCREATE)
        {
            const auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
            self = static_cast<CEditorWindow*>(create->lpCreateParams);
            self->m_window = window;
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        return self ? self->OnMessage(message, wParam, lParam) : DefWindowProcW(window, message, wParam, lParam);
    }

    static LRESULT CALLBACK PreviewProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == WM_CREATE)
        {
            const auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        }
        auto* self = reinterpret_cast<CEditorWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (message == WM_PAINT && self)
        {
            PAINTSTRUCT paint{};
            HDC dc = BeginPaint(window, &paint);
            self->PaintPreview(dc, window);
            EndPaint(window, &paint);
            return 0;
        }
        if (message == WM_LBUTTONDOWN && self)
        {
            self->PreviewButtonDown(window, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        }
        if (message == WM_MOUSEMOVE && self)
        {
            self->PreviewMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        }
        if (message == WM_LBUTTONUP && self)
        {
            self->PreviewButtonUp(window);
            return 0;
        }
        if (message == WM_CAPTURECHANGED && self)
        {
            self->m_dragging = false;
            return 0;
        }
        return DefWindowProcW(window, message, wParam, lParam);
    }

    static BOOL CALLBACK SetChildFont(HWND child, LPARAM param)
    {
        SendMessageW(child, WM_SETFONT, static_cast<WPARAM>(param), TRUE);
        return TRUE;
    }

    LRESULT OnMessage(UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message)
        {
        case WM_CREATE:
            CreateControls();
            return 0;
        case WM_SIZE:
            LayoutControls(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_COMMAND:
            OnCommand(LOWORD(wParam), HIWORD(wParam));
            return 0;
        case WM_NOTIFY:
            OnNotify(reinterpret_cast<NMHDR*>(lParam));
            return 0;
        case WM_CLOSE:
            if (ConfirmDiscard())
            {
                DestroyWindow(m_window);
            }
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(m_window, message, wParam, lParam);
        }
    }

    HWND AddButton(const wchar_t* text, int id)
    {
        return CreateWindowExW(
            0,
            L"BUTTON",
            text,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            0,
            0,
            80,
            26,
            m_window,
            reinterpret_cast<HMENU>(id),
            m_instance,
            nullptr
        );
    }

    HWND AddEdit(int id, DWORD style = ES_AUTOHSCROLL)
    {
        return CreateWindowExW(
            WS_EX_CLIENTEDGE,
            L"EDIT",
            L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
            0,
            0,
            100,
            24,
            m_window,
            reinterpret_cast<HMENU>(id),
            m_instance,
            nullptr
        );
    }

    void CreateControls()
    {
        INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES};
        InitCommonControlsEx(&controls);
        m_font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));

        m_open = AddButton(L"Открыть", IdOpen);
        m_save = AddButton(L"Сохранить", IdSave);
        m_saveAs = AddButton(L"Сохранить как", IdSaveAs);
        m_clone = AddButton(L"Клонировать", IdClone);
        m_delete = AddButton(L"Удалить", IdDelete);
        m_filter = AddEdit(IdFilter);
        SendMessageW(m_filter, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Фильтр: текст, ID или hash"));

        m_list = CreateWindowExW(
            WS_EX_CLIENTEDGE,
            WC_LISTVIEWW,
            L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
            0,
            0,
            300,
            400,
            m_window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(IdObjectList)),
            m_instance,
            nullptr
        );
        ListView_SetExtendedListViewStyle(m_list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
        constexpr std::array<std::pair<const wchar_t*, int>, 5> columns{
            {{L"#", 46}, {L"Object ID", 90}, {L"Hash", 100}, {L"Тип", 112}, {L"Текст", 190}}
        };
        for (std::size_t i = 0; i < columns.size(); ++i)
        {
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT | LVCF_WIDTH;
            column.pszText = const_cast<wchar_t*>(columns[i].first);
            column.cx = columns[i].second;
            ListView_InsertColumn(m_list, static_cast<int>(i), &column);
        }

        constexpr std::array<std::pair<int, const wchar_t*>, 18> fields{
            {
                {IdHash, L"Hash объекта"},
                {IdObjectId, L"Object ID"},
                {IdParent, L"Parent ID"},
                {IdType, L"Тип"},
                {IdLanguageHash, L"Language hash (SH)"},
                {IdObjectFlags, L"Флаги (OP[2])"},
                {IdLayer, L"Слой (OP[3])"},
                {IdX, L"X экрана (SA[7])"},
                {IdY, L"Глубина (SA[8])"},
                {IdZ, L"Y экрана (SA[9])"},
                {IdWidth, L"Ширина (SA[14])"},
                {IdHeight, L"Высота (SA[15])"},
                {IdTextWidth, L"Ширина текста (Sw)"},
                {IdAlignment, L"Выравнивание (Sj)"},
                {IdRed, L"Красный (SA[0])"},
                {IdGreen, L"Зелёный (SA[1])"},
                {IdBlue, L"Синий (SA[2])"},
                {IdAlpha, L"Альфа/видимость (SA[3])"}
            }
        };
        for (const auto& [id, label] : fields)
        {
            SField field;
            field.nId = id;
            field.wszLabel = label;
            field.hLabel = CreateWindowExW(
                0,
                L"STATIC",
                label,
                WS_CHILD | WS_VISIBLE,
                0,
                0,
                100,
                20,
                m_window,
                nullptr,
                m_instance,
                nullptr
            );
            field.hEdit = AddEdit(id);
            m_fields.push_back(field);
        }
        SendMessageW(GetField(IdObjectId), EM_SETREADONLY, TRUE, 0);
        SendMessageW(GetField(IdType), EM_SETREADONLY, TRUE, 0);

        m_textLabel = CreateWindowExW(
            0,
            L"STATIC",
            L"Текст (St)",
            WS_CHILD | WS_VISIBLE,
            0,
            0,
            100,
            20,
            m_window,
            nullptr,
            m_instance,
            nullptr
        );
        m_text = AddEdit(IdText, ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL);
        m_hashNameLabel = CreateWindowExW(
            0,
            L"STATIC",
            L"Имя для вычисления FE hash",
            WS_CHILD | WS_VISIBLE,
            0,
            0,
            100,
            20,
            m_window,
            nullptr,
            m_instance,
            nullptr
        );
        m_hashName = AddEdit(IdHashName);
        m_computeHash = AddButton(L"Вычислить", IdComputeHash);
        m_apply = AddButton(L"Применить", IdApply);
        m_previewAll = CreateWindowExW(
            0,
            L"BUTTON",
            L"Вся сцена (диагностика)",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX | BS_PUSHLIKE,
            0,
            0,
            210,
            24,
            m_window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(IdPreviewAll)),
            m_instance,
            nullptr
        );
        m_toggleProperties = AddButton(L"Свойства", IdToggleProperties);
        m_textures = AddButton(L"Текстуры...", IdTextures);
        m_preview = CreateWindowExW(
            WS_EX_CLIENTEDGE,
            kPreviewClass,
            L"",
            WS_CHILD | WS_VISIBLE,
            0,
            0,
            300,
            200,
            m_window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(IdPreview)),
            m_instance,
            this
        );
        m_status = CreateWindowExW(
            0,
            L"STATIC",
            L"Откройте извлечённый .fng файл",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            0,
            0,
            300,
            20,
            m_window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(IdStatus)),
            m_instance,
            nullptr
        );

        EnumChildWindows(m_window, &SetChildFont, reinterpret_cast<LPARAM>(m_font));
        SetPropertiesVisible(false);
        EnableEditor(false);
        AutoLoadTextures();
    }

    HWND GetField(int id) const
    {
        for (const auto& field : m_fields)
        {
            if (field.nId == id)
            {
                return field.hEdit;
            }
        }
        return nullptr;
    }

    void LayoutControls(int width, int height)
    {
        if (!m_list)
        {
            return;
        }
        constexpr int margin = 8;
        constexpr int toolbar = 64;
        const int left = std::max(520, width * 35 / 100);
        int x = margin;
        const std::array<std::pair<HWND, int>, 5> buttons{
            {{m_open, 76}, {m_save, 88}, {m_saveAs, 112}, {m_clone, 106}, {m_delete, 78}}
        };
        for (const auto& [button, size] : buttons)
        {
            MoveWindow(button, x, margin, size, 26, TRUE);
            x += size + 5;
        }
        MoveWindow(m_filter, margin, 38, std::max(120, left - margin * 2), 26, TRUE);
        MoveWindow(m_list, margin, toolbar + margin, left - margin * 2, std::max(120, height - toolbar - 38), TRUE);

        const int rightX = left + margin;
        const int rightWidth = std::max(300, width - rightX - margin);
        MoveWindow(m_toggleProperties, rightX, margin, 112, 26, TRUE);
        MoveWindow(m_previewAll, rightX + 120, margin, 220, 26, TRUE);
        MoveWindow(m_textures, rightX + 348, margin, 112, 26, TRUE);
        constexpr int previewY = toolbar + margin;
        const int previewHeight = m_propertiesVisible
                                      ? std::max(220, height - 460)
                                      : std::max(220, height - previewY - margin);
        MoveWindow(m_preview, rightX, previewY, rightWidth, previewHeight, TRUE);

        constexpr int columnGap = 12;
        const int columnWidth = (rightWidth - columnGap) / 2;
        const int labelWidth = std::min(170, columnWidth * 55 / 100);
        const int editWidth = columnWidth - labelWidth - 5;
        int rowY = previewY + previewHeight + 8;
        for (std::size_t i = 0; i < m_fields.size(); ++i)
        {
            const int column = static_cast<int>(i % 2u);
            if (column == 0 && i)
            {
                rowY += 29;
            }
            const int base = rightX + column * (columnWidth + columnGap);
            MoveWindow(m_fields[i].hLabel, base, rowY + 4, labelWidth, 20, TRUE);
            MoveWindow(m_fields[i].hEdit, base + labelWidth, rowY, editWidth, 24, TRUE);
        }
        rowY += 35;
        MoveWindow(m_textLabel, rightX, rowY + 4, 120, 20, TRUE);
        MoveWindow(m_text, rightX + 120, rowY, rightWidth - 120, 62, TRUE);
        rowY += 70;
        MoveWindow(m_hashNameLabel, rightX, rowY + 4, 185, 20, TRUE);
        MoveWindow(m_hashName, rightX + 185, rowY, std::max(80, rightWidth - 185 - 102), 24, TRUE);
        MoveWindow(m_computeHash, rightX + rightWidth - 96, rowY, 96, 24, TRUE);
        rowY += 32;
        MoveWindow(m_apply, rightX, rowY, 130, 28, TRUE);
        MoveWindow(m_status, rightX + 140, rowY + 5, rightWidth - 140, 22, TRUE);
        rowY += 36;
    }

    void OnCommand(int id, int notification)
    {
        if (id == IdOpen && notification == BN_CLICKED)
        {
            OpenDialog();
        }
        else if (id == IdSave && notification == BN_CLICKED)
        {
            Save(false);
        }
        else if (id == IdSaveAs && notification == BN_CLICKED)
        {
            Save(true);
        }
        else if (id == IdClone && notification == BN_CLICKED)
        {
            CloneSelected();
        }
        else if (id == IdDelete && notification == BN_CLICKED)
        {
            DeleteSelected();
        }
        else if (id == IdApply && notification == BN_CLICKED)
        {
            ApplySelected();
        }
        else if (id == IdComputeHash && notification == BN_CLICKED)
        {
            ComputeHash();
        }
        else if (id == IdFilter && notification == EN_CHANGE)
        {
            PopulateList();
        }
        else if (id == IdPreviewAll && notification == BN_CLICKED)
        {
            InvalidateRect(m_preview, nullptr, TRUE);
        }
        else if (id == IdToggleProperties && notification == BN_CLICKED)
        {
            SetPropertiesVisible(!m_propertiesVisible);
            RECT area{};
            GetClientRect(m_window, &area);
            LayoutControls(area.right, area.bottom);
            InvalidateRect(m_window, nullptr, TRUE);
        }
        else if (id == IdTextures && notification == BN_CLICKED)
        {
            SelectTextureDirectory();
        }
    }

    void OnNotify(const NMHDR* header)
    {
        if (!header || header->hwndFrom != m_list)
        {
            return;
        }
        if (header->code == LVN_ITEMCHANGED)
        {
            const auto* changed = reinterpret_cast<const NMLISTVIEW*>(header);
            if ((changed->uNewState & LVIS_SELECTED) != 0u)
            {
                SelectVisibleRow(changed->iItem);
            }
        }
    }

    bool ConfirmDiscard()
    {
        if (!m_dirty)
        {
            return true;
        }
        const int answer = MessageBoxW(
            m_window,
            L"В файле есть несохранённые изменения. Закрыть без сохранения?",
            L"CopPlayer FNG Editor",
            MB_YESNO | MB_ICONWARNING
        );
        return answer == IDYES;
    }

    void AutoLoadTextures()
    {
        std::array<wchar_t, 32768> executable{};
        const DWORD length = GetModuleFileNameW(nullptr, executable.data(), executable.size());
        if (!length || length >= static_cast<DWORD>(executable.size()))
        {
            return;
        }
        const auto directory = std::filesystem::path(executable.data()).parent_path() / L"frontb-textures";
        std::string ignored;
        if (m_textureCache.LoadDirectory(directory, ignored))
        {
            InvalidateRect(m_preview, nullptr, TRUE);
        }
    }

    void SelectTextureDirectory()
    {
        BROWSEINFOW browse{};
        browse.hwndOwner = m_window;
        browse.lpszTitle = L"Папка с извлечёнными FrontB DDS (HASH_NAME.dds)";
        browse.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        LPITEMIDLIST selected = SHBrowseForFolderW(&browse);
        if (!selected)
        {
            return;
        }
        std::array<wchar_t, MAX_PATH> path{};
        const bool resolved = SHGetPathFromIDListW(selected, path.data()) != FALSE;
        CoTaskMemFree(selected);
        if (!resolved)
        {
            return;
        }
        std::string error;
        if (!m_textureCache.LoadDirectory(path.data(), error))
        {
            ShowError(L"Не удалось загрузить текстуры", error);
            return;
        }
        std::wostringstream status;
        status << L"Загружено DDS-текстур: " << m_textureCache.Size();
        SetWindowTextW(m_status, status.str().c_str());
        InvalidateRect(m_preview, nullptr, TRUE);
    }

    void OpenDialog()
    {
        if (!ConfirmDiscard())
        {
            return;
        }
        std::array<wchar_t, 32768> path{};
        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof(dialog);
        dialog.hwndOwner = m_window;
        dialog.lpstrFilter = L"NFS frontend files (*.fng)\0*.fng\0All files\0*.*\0";
        dialog.lpstrFile = path.data();
        dialog.nMaxFile = static_cast<DWORD>(path.size());
        dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
        if (GetOpenFileNameW(&dialog))
        {
            OpenPath(path.data());
        }
    }

    bool OpenPath(const std::filesystem::path& path)
    {
        std::string error;
        if (!m_document.Load(path, error))
        {
            ShowError(L"Не удалось открыть FNG", error);
            return false;
        }
        m_path = path;
        m_dirty = false;
        m_selected = InvalidIndex();
        EnableEditor(true);
        PopulateList();
        if (!m_document.Objects().empty())
        {
            ReselectObject(0u);
        }
        UpdateTitle();
        std::wostringstream status;
        status << L"Объектов: " << m_document.Objects().size() << L"; размер: " << m_document.Bytes().size() <<
        L" байт";
        SetWindowTextW(m_status, status.str().c_str());
        return true;
    }

    void Save(bool saveAs)
    {
        if (m_document.Objects().empty())
        {
            return;
        }
        std::filesystem::path target = m_path;
        if (saveAs || target.empty())
        {
            std::array<wchar_t, 32768> path{};
            if (!target.empty())
            {
                lstrcpynW(path.data(), target.c_str(), path.size());
            }
            OPENFILENAMEW dialog{};
            dialog.lStructSize = sizeof(dialog);
            dialog.hwndOwner = m_window;
            dialog.lpstrFilter = L"NFS frontend files (*.fng)\0*.fng\0All files\0*.*\0";
            dialog.lpstrFile = path.data();
            dialog.nMaxFile = static_cast<DWORD>(path.size());
            dialog.lpstrDefExt = L"fng";
            dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
            if (!GetSaveFileNameW(&dialog))
            {
                return;
            }
            target = path.data();
        }
        std::string error;
        if (!m_document.Save(target, true, error))
        {
            ShowError(L"Не удалось сохранить FNG", error);
            return;
        }
        m_path = target;
        m_dirty = false;
        UpdateTitle();
        SetWindowTextW(m_status, L"Сохранено; предыдущая версия находится в .bak");
    }

    void PopulateList()
    {
        if (!m_list)
        {
            return;
        }
        const std::wstring filter = WindowText(m_filter);
        std::wstring upperFilter = filter;
        std::transform(
            upperFilter.begin(),
            upperFilter.end(),
            upperFilter.begin(),
            [](wchar_t value)
            {
                return static_cast<wchar_t>(towupper(value));
            }
        );
        SendMessageW(m_list, WM_SETREDRAW, FALSE, 0);
        ListView_DeleteAllItems(m_list);
        m_visibleObjects.clear();
        const auto& objects = m_document.Objects();
        for (std::size_t i = 0; i < objects.size(); ++i)
        {
            const auto& object = objects[i];
            std::wostringstream searchable;
            searchable << i << L' ' << object.nObjectId << L' ' << Hex(object.nNameHash) << L' ' << object.wszText;
            std::wstring upper = searchable.str();
            std::transform(
                upper.begin(),
                upper.end(),
                upper.begin(),
                [](wchar_t value)
                {
                    return static_cast<wchar_t>(towupper(value));
                }
            );
            if (!upperFilter.empty() && upper.find(upperFilter) == std::wstring::npos)
            {
                continue;
            }
            const int row = ListView_GetItemCount(m_list);
            m_visibleObjects.push_back(i);
            LVITEMW item{};
            item.mask = LVIF_TEXT | LVIF_PARAM;
            std::wstring index = std::to_wstring(i);
            item.pszText = index.data();
            item.iItem = row;
            item.lParam = static_cast<LPARAM>(i);
            ListView_InsertItem(m_list, &item);
            const std::array<std::wstring, 4> values{
                {
                    std::to_wstring(object.nObjectId),
                    Hex(object.nNameHash),
                    std::to_wstring(object.nType) + L" " + TypeName(object.nType),
                    object.wszText
                }
            };
            for (std::size_t column = 0; column < values.size(); ++column) ListView_SetItemText(
                m_list,
                row,
                static_cast<int>(column + 1u),
                const_cast<wchar_t*>(values[column].c_str())
            );
        }
        SendMessageW(m_list, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(m_list, nullptr, TRUE);
    }

    void SelectVisibleRow(int row)
    {
        if (row < 0 || static_cast<std::size_t>(row) >= m_visibleObjects.size())
        {
            return;
        }
        m_selected = m_visibleObjects[static_cast<std::size_t>(row)];
        PresentSelected();
    }

    void SetField(int id, const std::wstring& text, bool enabled)
    {
        HWND field = GetField(id);
        SetWindowTextW(field, enabled ? text.c_str() : L"");
        EnableWindow(field, enabled);
    }

    void PresentSelected()
    {
        if (m_selected >= m_document.Objects().size())
        {
            return;
        }
        const auto& object = m_document.Objects()[m_selected];
        SetField(IdHash, Hex(object.nNameHash), true);
        SetField(IdObjectId, std::to_wstring(object.nObjectId), true);
        SetField(IdParent, object.bHasParent ? std::to_wstring(object.nParentId) : L"", object.bHasParent);
        SetField(IdType, std::to_wstring(object.nType) + L" — " + TypeName(object.nType), true);
        SetWindowTextW(m_text, object.wszText.c_str());
        EnableWindow(m_text, m_document.FindProperty(m_selected, CDocument::Tag('S', 't')) != nullptr);

        PresentU32(IdLanguageHash, CDocument::Tag('S', 'H'), 0u, true);
        PresentU32(IdObjectFlags, CDocument::Tag('O', 'P'), 2u, true);
        PresentU32(IdLayer, CDocument::Tag('O', 'P'), 3u, false);
        PresentFloat(IdX, 7u);
        PresentFloat(IdY, 8u);
        PresentFloat(IdZ, 9u);
        PresentFloat(IdWidth, 14u);
        PresentFloat(IdHeight, 15u);
        PresentU32(IdTextWidth, CDocument::Tag('S', 'w'), 0u, false);
        PresentU32(IdAlignment, CDocument::Tag('S', 'j'), 0u, false);
        PresentU32(IdRed, CDocument::Tag('S', 'A'), 0u, false);
        PresentU32(IdGreen, CDocument::Tag('S', 'A'), 1u, false);
        PresentU32(IdBlue, CDocument::Tag('S', 'A'), 2u, false);
        PresentU32(IdAlpha, CDocument::Tag('S', 'A'), 3u, false);

        std::wostringstream status;
        status << L"ObjD: 0x" << std::hex << std::uppercase << object.nObjectDataOffset << L"; свойства: ";
        for (const auto& property : object.properties)
        {
            status << Widen(CDocument::TagName(property.nTag)) << L' ';
        }
        SetWindowTextW(m_status, status.str().c_str());
        InvalidateRect(m_preview, nullptr, TRUE);
    }

    void PresentU32(int id, std::uint16_t tag, std::size_t element, bool hex)
    {
        std::uint32_t value = 0;
        const bool exists = m_document.ReadPropertyU32(m_selected, tag, element, value);
        SetField(id, exists ? (hex ? Hex(value) : std::to_wstring(value)) : L"", exists);
    }

    void PresentFloat(int id, std::size_t element)
    {
        float value = 0.0f;
        const bool exists = m_document.ReadPropertyFloat(m_selected, CDocument::Tag('S', 'A'), element, value);
        SetField(id, exists ? FloatText(value) : L"", exists);
    }

    bool ApplyU32(int id, std::uint16_t tag, std::size_t element, std::string& error)
    {
        if (!IsWindowEnabled(GetField(id)))
        {
            return true;
        }
        std::uint32_t value = 0;
        if (!ParseU32(GetField(id), value))
        {
            error = "invalid integer field";
            return false;
        }
        return m_document.SetPropertyU32At(m_selected, tag, element, value, error);
    }

    bool ApplyFloat(int id, std::size_t element, std::string& error)
    {
        if (!IsWindowEnabled(GetField(id)))
        {
            return true;
        }
        float value = 0.0f;
        if (!ParseFloat(GetField(id), value))
        {
            error = "invalid floating-point field";
            return false;
        }
        return m_document.SetPropertyFloat(m_selected, CDocument::Tag('S', 'A'), element, value, error);
    }

    void ApplySelected()
    {
        if (m_selected >= m_document.Objects().size())
        {
            return;
        }
        const CDocument before = m_document;
        const auto rollback = [this, &before]()
        {
            m_document = before;
            PopulateList();
            ReselectObject(m_selected);
        };
        std::string error;
        std::uint32_t hash = 0;
        if (!ParseU32(GetField(IdHash), hash) || !m_document.SetNameHash(m_selected, hash, error))
        {
            rollback();
            if (error.empty())
            {
                error = "invalid object hash";
            }
            ShowError(L"Не удалось применить hash", error);
            return;
        }
        if (IsWindowEnabled(GetField(IdParent)))
        {
            std::uint32_t parent = 0;
            if (!ParseU32(GetField(IdParent), parent) || !m_document.SetParentId(m_selected, parent, error))
            {
                rollback();
                if (error.empty())
                {
                    error = "invalid parent id";
                }
                ShowError(L"Не удалось применить Parent ID", error);
                return;
            }
        }
        if (IsWindowEnabled(m_text) && !m_document.SetText(m_selected, WindowText(m_text), error))
        {
            rollback();
            ShowError(L"Не удалось применить текст", error);
            return;
        }
        const std::array<std::tuple<int, std::uint16_t, std::size_t>, 9> integers{
            {
                {IdLanguageHash, CDocument::Tag('S', 'H'), 0u},
                {IdObjectFlags, CDocument::Tag('O', 'P'), 2u},
                {IdLayer, CDocument::Tag('O', 'P'), 3u},
                {IdTextWidth, CDocument::Tag('S', 'w'), 0u},
                {IdAlignment, CDocument::Tag('S', 'j'), 0u},
                {IdRed, CDocument::Tag('S', 'A'), 0u},
                {IdGreen, CDocument::Tag('S', 'A'), 1u},
                {IdBlue, CDocument::Tag('S', 'A'), 2u},
                {IdAlpha, CDocument::Tag('S', 'A'), 3u}
            }
        };
        for (const auto& [id, tag, element] : integers)
        {
            if (!ApplyU32(id, tag, element, error))
            {
                rollback();
                ShowError(L"Не удалось применить числовое поле", error);
                return;
            }
        }
        constexpr std::array<std::pair<int, std::size_t>, 5> floats{
            {{IdX, 7u}, {IdY, 8u}, {IdZ, 9u}, {IdWidth, 14u}, {IdHeight, 15u}}
        };
        for (const auto& [id, element] : floats)
        {
            if (!ApplyFloat(id, element, error))
            {
                rollback();
                ShowError(L"Не удалось применить координату", error);
                return;
            }
        }
        m_dirty = true;
        PopulateList();
        ReselectObject(m_selected);
        UpdateTitle();
        SetWindowTextW(m_status, L"Изменения применены в памяти; сохраните файл");
    }

    void CloneSelected()
    {
        if (m_selected >= m_document.Objects().size())
        {
            return;
        }
        const auto& source = m_document.Objects()[m_selected];
        std::size_t created = 0;
        std::string error;
        const std::uint32_t parent = source.bHasParent ? source.nParentId : 0u;
        std::uint32_t newHash = source.nNameHash + 1u;
        if (!m_document.CloneObject(m_selected, newHash, parent, created, error))
        {
            ShowError(L"Не удалось клонировать объект", error);
            return;
        }
        m_dirty = true;
        PopulateList();
        ReselectObject(created);
        UpdateTitle();
    }

    void DeleteSelected()
    {
        if (m_selected >= m_document.Objects().size())
        {
            return;
        }
        if (MessageBoxW(
                m_window,
                L"Удалить выбранный FOb вместе со скриптами объекта?",
                L"CopPlayer FNG Editor",
                MB_YESNO | MB_ICONWARNING
            ) != IDYES)
        {
            return;
        }
        const std::size_t next = m_selected ? m_selected - 1u : 0u;
        std::string error;
        if (!m_document.DeleteObject(m_selected, error))
        {
            ShowError(L"Не удалось удалить объект", error);
            return;
        }
        m_dirty = true;
        PopulateList();
        if (!m_document.Objects().empty())
        {
            ReselectObject(next);
        }
        UpdateTitle();
    }

    void ReselectObject(std::size_t object)
    {
        m_selected = object;
        for (std::size_t row = 0; row < m_visibleObjects.size(); ++row)
        {
            if (m_visibleObjects[row] != object)
            {
                continue;
            }
            ListView_SetItemState(
                m_list,
                static_cast<int>(row),
                LVIS_SELECTED | LVIS_FOCUSED,
                LVIS_SELECTED | LVIS_FOCUSED
            );
            ListView_EnsureVisible(m_list, static_cast<int>(row), FALSE);
            break;
        }
        PresentSelected();
    }

    void ComputeHash()
    {
        const std::wstring name = WindowText(m_hashName);
        if (name.empty())
        {
            return;
        }
        const int bytes = WideCharToMultiByte(
            CP_UTF8,
            0,
            name.data(),
            static_cast<int>(name.size()),
            nullptr,
            0,
            nullptr,
            nullptr
        );
        std::string utf8(static_cast<std::size_t>(bytes), '\0');
        WideCharToMultiByte(
            CP_UTF8,
            0,
            name.data(),
            static_cast<int>(name.size()),
            utf8.data(),
            bytes,
            nullptr,
            nullptr
        );
        SetWindowTextW(GetField(IdHash), Hex(CDocument::HashName(utf8)).c_str());
    }

    SPreviewTransform PreviewTransform(HWND window) const
    {
        RECT area{};
        GetClientRect(window, &area);
        constexpr int header = 28;
        constexpr int footer = 24;
        constexpr int margin = 8;
        const int availableWidth = std::max(1, static_cast<int>(area.right) - margin * 2);
        const int availableHeight = std::max(1, static_cast<int>(area.bottom) - header - footer - margin * 2);
        const float scale = std::max(0.01f, std::min(availableWidth / 640.0f, availableHeight / 480.0f));
        const int width = static_cast<int>(640.0f * scale);
        const int height = static_cast<int>(480.0f * scale);
        const int left = (area.right - width) / 2;
        const int top = header + margin + (availableHeight - height) / 2;
        return {{left, top, left + width, top + height}, scale};
    }

    POINT SceneToPreview(const SPreviewTransform& transform, float x, float y) const
    {
        return {
            transform.canvas.left + static_cast<int>((x + 320.0f) * transform.fScale),
            transform.canvas.top + static_cast<int>((y + 240.0f) * transform.fScale)
        };
    }

    std::vector<SSceneItem> BuildScene() const
    {
        const auto& objects = m_document.Objects();
        std::vector<SSceneItem> scene(objects.size());
        std::unordered_map<std::uint32_t, std::size_t> byId;
        for (std::size_t i = 0; i < objects.size(); ++i)
        {
            byId[objects[i].nObjectId] = i;
        }
        std::vector<unsigned char> state(objects.size(), 0u);
        std::function<void(std::size_t)> resolve = [&](std::size_t index)
        {
            if (index >= objects.size() || state[index] == 2u)
            {
                return;
            }
            if (state[index] == 1u)
            {
                // Malformed cyclic parent links are kept local in Preview.
                state[index] = 2u;
                return;
            }
            state[index] = 1u;
            const auto& object = objects[index];
            auto& item = scene[index];
            item.nObject = index;
            item.nType = object.nType;
            item.nHash = object.nNameHash;
            item.wszLabel = object.wszText;

            float localX = 0.0f, localY = 0.0f, localDepth = 0.0f;
            m_document.ReadPropertyFloat(index, CDocument::Tag('S', 'A'), 7u, localX);
            m_document.ReadPropertyFloat(index, CDocument::Tag('S', 'A'), 9u, localY);
            m_document.ReadPropertyFloat(index, CDocument::Tag('S', 'A'), 8u, localDepth);
            float ownScaleX = 1.0f, ownScaleY = 1.0f;
            if (object.nType == 1u || object.nType == 9u || object.nType == 10u || object.nType == 11u || object.nType
                == 12u)
            {
                m_document.ReadPropertyFloat(index, CDocument::Tag('S', 'A'), 14u, item.fWidth);
                m_document.ReadPropertyFloat(index, CDocument::Tag('S', 'A'), 15u, item.fHeight);
                m_document.ReadPropertyFloat(index, CDocument::Tag('S', 'A'), 19u, ownScaleX);
                m_document.ReadPropertyFloat(index, CDocument::Tag('S', 'A'), 20u, ownScaleY);
                std::uint32_t resource = 0;
                if (m_document.ReadPropertyU32(index, CDocument::Tag('I', 'f'), 0u, resource) && resource < m_document.
                    ResourceNames().size())
                {
                    item.wszLabel = Widen(m_document.ResourceNames()[resource]);
                }
            }
            else if (object.nType == 2u)
            {
                std::uint32_t textWidth = 0;
                if (m_document.ReadPropertyU32(index, CDocument::Tag('S', 'w'), 0u, textWidth))
                {
                    item.fWidth = static_cast<float>(textWidth);
                }
                m_document.ReadPropertyFloat(index, CDocument::Tag('S', 'A'), 14u, ownScaleX);
                m_document.ReadPropertyFloat(index, CDocument::Tag('S', 'A'), 15u, ownScaleY);
                m_document.ReadPropertyU32(index, CDocument::Tag('S', 'j'), 0u, item.nAlignment);
                if (item.fWidth < 4.0f)
                {
                    item.fWidth = std::max(40.0f, static_cast<float>(item.wszLabel.size()) * 9.0f);
                }
                item.fHeight = 20.0f;
            }
            else if (object.nType == 5u)
            {
                m_document.ReadPropertyFloat(index, CDocument::Tag('S', 'A'), 14u, ownScaleX);
                m_document.ReadPropertyFloat(index, CDocument::Tag('S', 'A'), 15u, ownScaleY);
            }
            if (!std::isfinite(ownScaleX) || std::fabs(ownScaleX) < 0.0001f)
            {
                ownScaleX = 1.0f;
            }
            if (!std::isfinite(ownScaleY) || std::fabs(ownScaleY) < 0.0001f)
            {
                ownScaleY = 1.0f;
            }

            item.fX = localX;
            item.fY = localY;
            item.fDepth = localDepth;
            item.fScaleX = ownScaleX;
            item.fScaleY = ownScaleY;
            item.nRed = item.nGreen = item.nBlue = item.nAlpha = 255u;
            m_document.ReadPropertyU32(index, CDocument::Tag('S', 'A'), 0u, item.nRed);
            m_document.ReadPropertyU32(index, CDocument::Tag('S', 'A'), 1u, item.nGreen);
            m_document.ReadPropertyU32(index, CDocument::Tag('S', 'A'), 2u, item.nBlue);
            m_document.ReadPropertyU32(index, CDocument::Tag('S', 'A'), 3u, item.nAlpha);

            if (object.bHasParent)
            {
                const auto found = byId.find(object.nParentId);
                if (found != byId.end() && found->second != index)
                {
                    resolve(found->second);
                    const auto& parent = scene[found->second];
                    item.fX = parent.fX + localX * parent.fScaleX;
                    item.fY = parent.fY + localY * parent.fScaleY;
                    item.fDepth = parent.fDepth + localDepth;
                    item.fScaleX *= parent.fScaleX;
                    item.fScaleY *= parent.fScaleY;
                    item.nAlpha = item.nAlpha * parent.nAlpha / 255u;
                }
            }
            state[index] = 2u;
        };
        for (std::size_t i = 0; i < objects.size(); ++i)
        {
            resolve(i);
        }
        return scene;
    }

    std::size_t PreviewBranchRoot() const
    {
        const auto& objects = m_document.Objects();
        if (m_selected >= objects.size())
        {
            return InvalidIndex();
        }
        if (objects[m_selected].nType == 4u || objects[m_selected].nType == 5u || objects[m_selected].nType == 6u)
        {
            return m_selected;
        }
        std::unordered_map<std::uint32_t, std::size_t> byId;
        for (std::size_t i = 0; i < objects.size(); ++i)
        {
            byId[objects[i].nObjectId] = i;
        }
        std::size_t root = m_selected;
        for (std::size_t guard = 0; guard < objects.size(); ++guard)
        {
            if (!objects[root].bHasParent)
            {
                break;
            }
            const auto found = byId.find(objects[root].nParentId);
            if (found == byId.end() || found->second == root)
            {
                break;
            }
            root = found->second;
        }
        return root;
    }

    bool IsInPreviewBranch(std::size_t object, std::size_t branchRoot) const
    {
        if (branchRoot == InvalidIndex())
        {
            return true;
        }
        const auto& objects = m_document.Objects();
        if (object >= objects.size())
        {
            return false;
        }
        std::unordered_map<std::uint32_t, std::size_t> byId;
        for (std::size_t i = 0; i < objects.size(); ++i)
        {
            byId[objects[i].nObjectId] = i;
        }
        std::size_t current = object;
        for (std::size_t guard = 0; guard < objects.size(); ++guard)
        {
            if (current == branchRoot)
            {
                return true;
            }
            if (!objects[current].bHasParent)
            {
                break;
            }
            const auto found = byId.find(objects[current].nParentId);
            if (found == byId.end() || found->second == current)
            {
                break;
            }
            current = found->second;
        }
        return false;
    }

    bool ShowWholeScene() const
    {
        return m_previewAll && SendMessageW(m_previewAll, BM_GETCHECK, 0, 0) == BST_CHECKED;
    }

    RECT SceneItemRect(const SSceneItem& item, const SPreviewTransform& transform) const
    {
        const POINT center = SceneToPreview(transform, item.fX, item.fY);
        float width = std::fabs(item.fWidth * item.fScaleX);
        float height = std::fabs(item.fHeight * item.fScaleY);
        if (!std::isfinite(width) || width < 4.0f)
        {
            width = 12.0f;
        }
        if (!std::isfinite(height) || height < 4.0f)
        {
            height = 12.0f;
        }
        const int halfWidth = std::max(3, static_cast<int>(width * transform.fScale / 2.0f));
        const int halfHeight = std::max(3, static_cast<int>(height * transform.fScale / 2.0f));
        RECT result{center.x - halfWidth, center.y - halfHeight, center.x + halfWidth, center.y + halfHeight};
        if (item.nType == 2u)
        {
            if (item.nAlignment == 0u)
            {
                result.left = center.x;
                result.right = center.x + halfWidth * 2;
            }
            else if (item.nAlignment == 2u)
            {
                result.left = center.x - halfWidth * 2;
                result.right = center.x;
            }
        }
        return result;
    }

    void PaintPreview(HDC dc, HWND window)
    {
        RECT area{};
        GetClientRect(window, &area);
        HBRUSH outer = CreateSolidBrush(RGB(43, 43, 43));
        FillRect(dc, &area, outer);
        DeleteObject(outer);
        SetBkMode(dc, TRANSPARENT);
        SelectObject(dc, m_font);
        SetTextColor(dc, RGB(225, 225, 225));
        RECT title = area;
        title.top = 5;
        const bool wholeScene = ShowWholeScene();
        const std::wstring titleText = wholeScene
                                           ? L"FEng Preview — вся сцена 640×480 (диагностика)"
                                           : L"FEng Preview — ветка выбранного объекта; перетаскивание меняет X/Y";
        DrawTextW(dc, titleText.c_str(), -1, &title, DT_TOP | DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        const SPreviewTransform transform = PreviewTransform(window);
        HBRUSH canvasBrush = CreateSolidBrush(RGB(91, 91, 91));
        FillRect(dc, &transform.canvas, canvasBrush);
        DeleteObject(canvasBrush);
        const int savedDc = SaveDC(dc);
        IntersectClipRect(
            dc,
            transform.canvas.left,
            transform.canvas.top,
            transform.canvas.right,
            transform.canvas.bottom
        );

        HPEN minor = CreatePen(PS_SOLID, 1, RGB(105, 105, 105));
        HPEN major = CreatePen(PS_SOLID, 1, RGB(128, 128, 128));
        for (int x = -320; x <= 320; x += 20)
        {
            HGDIOBJ old = SelectObject(dc, (x % 100) ? minor : major);
            const POINT a = SceneToPreview(transform, static_cast<float>(x), -240.0f);
            const POINT b = SceneToPreview(transform, static_cast<float>(x), 240.0f);
            MoveToEx(dc, a.x, a.y, nullptr);
            LineTo(dc, b.x, b.y);
            SelectObject(dc, old);
        }
        for (int y = -240; y <= 240; y += 20)
        {
            HGDIOBJ old = SelectObject(dc, (y % 100) ? minor : major);
            const POINT a = SceneToPreview(transform, -320.0f, static_cast<float>(y));
            const POINT b = SceneToPreview(transform, 320.0f, static_cast<float>(y));
            MoveToEx(dc, a.x, a.y, nullptr);
            LineTo(dc, b.x, b.y);
            SelectObject(dc, old);
        }
        DeleteObject(minor);
        DeleteObject(major);

        auto scene = BuildScene();
        const std::size_t branchRoot = wholeScene ? InvalidIndex() : PreviewBranchRoot();
        std::stable_sort(
            scene.begin(),
            scene.end(),
            [](const SSceneItem& a, const SSceneItem& b)
            {
                return a.fDepth < b.fDepth;
            }
        );
        for (const auto& item : scene)
        {
            if (!IsInPreviewBranch(item.nObject, branchRoot))
            {
                continue;
            }
            if (item.nType == 5u || item.nType == 6u || item.nType == 4u)
            {
                continue;
            }
            const bool selected = item.nObject == m_selected;
            RECT bounds = SceneItemRect(item, transform);
            const int red = static_cast<int>(std::min(item.nRed, 255u));
            const int green = static_cast<int>(std::min(item.nGreen, 255u));
            const int blue = static_cast<int>(std::min(item.nBlue, 255u));
            const bool blackTint = red == 0 && green == 0 && blue == 0;
            const COLORREF color = item.nAlpha
                                       ? (blackTint ? RGB(205, 205, 205) : RGB(red, green, blue))
                                       : RGB(65, 65, 65);
            HPEN pen = CreatePen(
                selected ? PS_SOLID : (item.nAlpha ? PS_SOLID : PS_DOT),
                selected ? 2 : 1,
                selected ? RGB(255, 170, 0) : color
            );
            HGDIOBJ oldPen = SelectObject(dc, pen);
            HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
            if (item.nType == 2u)
            {
                const int fontHeight = std::max(
                    8,
                    static_cast<int>(17.0f * std::fabs(item.fScaleY) * transform.fScale)
                );
                HFONT font = CreateFontW(
                    -fontHeight,
                    0,
                    0,
                    0,
                    FW_SEMIBOLD,
                    FALSE,
                    FALSE,
                    FALSE,
                    DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS,
                    CLIP_DEFAULT_PRECIS,
                    ANTIALIASED_QUALITY,
                    DEFAULT_PITCH | FF_DONTCARE,
                    L"Arial"
                );
                HGDIOBJ oldFont = SelectObject(dc, font);
                SetTextColor(dc, selected ? RGB(255, 190, 40) : color);
                UINT format = DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS;
                if (item.nAlignment == 2u)
                {
                    format |= DT_RIGHT;
                }
                else if (item.nAlignment == 4u || item.nAlignment == 5u)
                {
                    format |= DT_CENTER;
                }
                else
                {
                    format |= DT_LEFT;
                }
                DrawTextW(dc, item.wszLabel.c_str(), -1, &bounds, format);
                SelectObject(dc, oldFont);
                DeleteObject(font);
                if (selected)
                {
                    Rectangle(dc, bounds.left, bounds.top, bounds.right, bounds.bottom);
                }
            }
            else
            {
                const bool image = item.nType == 1u || item.nType == 9u || item.nType == 10u || item.nType == 11u ||
                                   item.nType == 12u;
                const bool textured = image && m_textureCache.Draw(
                                          dc,
                                          item.nHash,
                                          bounds,
                                          static_cast<std::uint8_t>(std::min(item.nAlpha, 255u))
                                      );
                if (!textured)
                {
                    HBRUSH fill = CreateSolidBrush(item.nAlpha ? color : RGB(70, 70, 70));
                    FillRect(dc, &bounds, fill);
                    DeleteObject(fill);
                    if (!image)
                    {
                        MoveToEx(dc, bounds.left, bounds.top, nullptr);
                        LineTo(dc, bounds.right, bounds.bottom);
                        MoveToEx(dc, bounds.right, bounds.top, nullptr);
                        LineTo(dc, bounds.left, bounds.bottom);
                    }
                }
                Rectangle(dc, bounds.left, bounds.top, bounds.right, bounds.bottom);
                if (selected)
                {
                    RECT caption = bounds;
                    InflateRect(&caption, -3, -3);
                    SetTextColor(dc, RGB(255, 190, 40));
                    DrawTextW(
                        dc,
                        item.wszLabel.c_str(),
                        -1,
                        &caption,
                        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS
                    );
                }
            }
            SelectObject(dc, oldBrush);
            SelectObject(dc, oldPen);
            DeleteObject(pen);
        }

        if (m_selected < m_document.Objects().size())
        {
            const auto found = std::find_if(
                scene.begin(),
                scene.end(),
                [this](const SSceneItem& item)
                {
                    return item.nObject == m_selected;
                }
            );
            if (found != scene.end() && (found->nType == 4u || found->nType == 5u || found->nType == 6u))
            {
                const POINT point = SceneToPreview(transform, found->fX, found->fY);
                HPEN pen = CreatePen(PS_SOLID, 2, RGB(255, 170, 0));
                HGDIOBJ old = SelectObject(dc, pen);
                MoveToEx(dc, point.x - 8, point.y, nullptr);
                LineTo(dc, point.x + 9, point.y);
                MoveToEx(dc, point.x, point.y - 8, nullptr);
                LineTo(dc, point.x, point.y + 9);
                SelectObject(dc, old);
                DeleteObject(pen);
            }
        }

        RestoreDC(dc, savedDc);
        HPEN border = CreatePen(PS_SOLID, 1, RGB(155, 155, 155));
        HGDIOBJ oldBorder = SelectObject(dc, border);
        HGDIOBJ oldBorderBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
        Rectangle(dc, transform.canvas.left, transform.canvas.top, transform.canvas.right, transform.canvas.bottom);
        SelectObject(dc, oldBorderBrush);
        SelectObject(dc, oldBorder);
        DeleteObject(border);

        RECT footer = area;
        footer.top = area.bottom - 22;
        SetTextColor(dc, RGB(210, 210, 210));
        std::wstring footerText = L"Серый: alpha=0/скрыт скриптом";
        if (m_selected < m_document.Objects().size())
        {
            const auto& object = m_document.Objects()[m_selected];
            footerText = std::wstring(TypeName(object.nType)) + L"  " + Hex(object.nNameHash) + L"  |  " + footerText;
        }
        if (m_textureCache.Size())
        {
            footerText += L"  |  DDS: " + std::to_wstring(m_textureCache.Size());
        }
        DrawTextW(dc, footerText.c_str(), -1, &footer, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    std::size_t HitTestPreview(HWND window, int x, int y) const
    {
        const POINT point{x, y};
        auto scene = BuildScene();
        const std::size_t branchRoot = ShowWholeScene() ? InvalidIndex() : PreviewBranchRoot();
        std::stable_sort(
            scene.begin(),
            scene.end(),
            [](const SSceneItem& a, const SSceneItem& b)
            {
                return a.fDepth < b.fDepth;
            }
        );
        const auto transform = PreviewTransform(window);
        for (auto it = scene.rbegin(); it != scene.rend(); ++it)
        {
            if (!IsInPreviewBranch(it->nObject, branchRoot))
            {
                continue;
            }
            if (it->nType == 4u || it->nType == 5u || it->nType == 6u)
            {
                continue;
            }
            RECT bounds = SceneItemRect(*it, transform);
            InflateRect(&bounds, 3, 3);
            if (PtInRect(&bounds, point))
            {
                return it->nObject;
            }
        }
        return InvalidIndex();
    }

    void PreviewButtonDown(HWND window, int x, int y)
    {
        const std::size_t hit = HitTestPreview(window, x, y);
        if (hit == InvalidIndex())
        {
            return;
        }
        ReselectObject(hit);
        float localX = 0.0f, localY = 0.0f;
        if (!m_document.ReadPropertyFloat(hit, CDocument::Tag('S', 'A'), 7u, localX) || !m_document.ReadPropertyFloat(
                hit,
                CDocument::Tag('S', 'A'),
                9u,
                localY
            ))
        {
            return;
        }
        m_dragging = true;
        m_dragStart = {x, y};
        m_dragObjectX = localX;
        m_dragObjectY = localY;
        SetCapture(window);
    }

    void PreviewMouseMove(int x, int y)
    {
        if (!m_dragging || m_selected >= m_document.Objects().size())
        {
            return;
        }
        const auto transform = PreviewTransform(m_preview);
        const float nextX = m_dragObjectX + (x - m_dragStart.x) / transform.fScale;
        const float nextY = m_dragObjectY + (y - m_dragStart.y) / transform.fScale;
        std::string error;
        if (!m_document.SetPropertyFloat(m_selected, CDocument::Tag('S', 'A'), 7u, nextX, error) || !m_document.
            SetPropertyFloat(m_selected, CDocument::Tag('S', 'A'), 9u, nextY, error))
        {
            m_dragging = false;
            ReleaseCapture();
            return;
        }
        m_dirty = true;
        SetWindowTextW(GetField(IdX), FloatText(nextX).c_str());
        SetWindowTextW(GetField(IdZ), FloatText(nextY).c_str());
        UpdateTitle();
        InvalidateRect(m_preview, nullptr, FALSE);
    }

    void PreviewButtonUp(HWND window)
    {
        if (!m_dragging)
        {
            return;
        }
        m_dragging = false;
        if (GetCapture() == window)
        {
            ReleaseCapture();
        }
        PopulateList();
        ReselectObject(m_selected);
        SetWindowTextW(m_status, L"Позиция изменена в Preview; сохраните файл");
    }

    void SetPropertiesVisible(bool visible)
    {
        m_propertiesVisible = visible;
        const int command = visible ? SW_SHOW : SW_HIDE;
        for (const auto& field : m_fields)
        {
            ShowWindow(field.hLabel, command);
            ShowWindow(field.hEdit, command);
        }
        const HWND controls[] = {m_textLabel, m_text, m_hashNameLabel, m_hashName, m_computeHash, m_apply, m_status};
        for (HWND control : controls)
        {
            if (control)
            {
                ShowWindow(control, command);
            }
        }
        if (m_toggleProperties)
        {
            SetWindowTextW(m_toggleProperties, visible ? L"Скрыть свойства" : L"Свойства");
        }
    }

    void EnableEditor(bool enabled)
    {
        EnableWindow(m_save, enabled);
        EnableWindow(m_saveAs, enabled);
        EnableWindow(m_clone, enabled);
        EnableWindow(m_delete, enabled);
        EnableWindow(m_apply, enabled);
        EnableWindow(m_previewAll, enabled);
        EnableWindow(m_toggleProperties, enabled);
        EnableWindow(m_list, enabled);
        for (const auto& field : m_fields)
        {
            EnableWindow(field.hEdit, false);
        }
        EnableWindow(m_text, false);
    }

    void UpdateTitle()
    {
        std::wstring title = L"CopPlayer FNG Editor";
        if (!m_path.empty())
        {
            title += L" — ";
            title += m_path.filename().wstring();
        }
        if (m_dirty)
        {
            title += L" *";
        }
        SetWindowTextW(m_window, title.c_str());
    }

    void ShowError(const wchar_t* title, const std::string& error)
    {
        MessageBoxW(m_window, Widen(error).c_str(), title, MB_OK | MB_ICONERROR);
    }

    static constexpr std::size_t InvalidIndex()
    {
        return std::numeric_limits<std::size_t>::max();
    }

    HINSTANCE m_instance = nullptr;
    HWND m_window = nullptr;
    HFONT m_font = nullptr;
    HWND m_open = nullptr;
    HWND m_save = nullptr;
    HWND m_saveAs = nullptr;
    HWND m_clone = nullptr;
    HWND m_delete = nullptr;
    HWND m_filter = nullptr;
    HWND m_list = nullptr;
    HWND m_textLabel = nullptr;
    HWND m_text = nullptr;
    HWND m_hashNameLabel = nullptr;
    HWND m_hashName = nullptr;
    HWND m_computeHash = nullptr;
    HWND m_apply = nullptr;
    HWND m_previewAll = nullptr;
    HWND m_toggleProperties = nullptr;
    HWND m_textures = nullptr;
    HWND m_preview = nullptr;
    HWND m_status = nullptr;
    std::vector<SField> m_fields;
    std::vector<std::size_t> m_visibleObjects;
    CDocument m_document;
    CTextureCache m_textureCache;
    std::filesystem::path m_path;
    std::size_t m_selected = InvalidIndex();
    bool m_dirty = false;
    bool m_propertiesVisible = false;
    bool m_dragging = false;
    POINT m_dragStart{};
    float m_dragObjectX = 0.0f;
    float m_dragObjectY = 0.0f;
};
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
    CEditorWindow editor;
    if (!editor.Create(instance, show))
    {
        return 1;
    }

    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc >= 2)
    {
        editor.OpenInitial(argv[1]);
    }
    if (argv)
    {
        LocalFree(argv);
    }

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        if (!IsDialogMessageW(editor.Window(), &message))
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    return static_cast<int>(message.wParam);
}
