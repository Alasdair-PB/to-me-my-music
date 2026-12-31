#include "folder_dialog.h"

#include "platform/check.h"

#include <shobjidl.h>
#include <wrl/client.h>

namespace to_me_my_music::app {

std::optional<std::filesystem::path> ask_for_folder(HWND owner, const wchar_t* title)
{
    using Microsoft::WRL::ComPtr;
    using platform::check;
    constexpr char message[] = "Could not open the folder.";
    ComPtr<IFileOpenDialog> dialog;
    ComPtr<IShellItem> folder;
    wchar_t* path = nullptr;
    check(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)), message);
    check(dialog->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST), message);
    dialog->SetTitle(title);
    const HRESULT answer = dialog->Show(GetAncestor(owner, GA_ROOT));
    if (answer == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        return std::nullopt;
    }
    check(answer, message);
    check(dialog->GetResult(&folder), message);
    check(folder->GetDisplayName(SIGDN_FILESYSPATH, &path), message);
    const std::filesystem::path result = path;
    CoTaskMemFree(path);
    return result;
}

} // namespace to_me_my_music::app
