#include "config_parser.h"
#include "router.h"
#include "win32_integration.h"
#include "settings_window.h"

#include <windows.h>
#include <shellapi.h>
#include <objbase.h>
#include <filesystem>
#include <string>
#include <system_error>

namespace {

std::filesystem::path GetCurrentExePath() {
    std::wstring buffer(MAX_PATH, L'\0');
    DWORD len = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (len == 0) {
        return {};
    }
    buffer.resize(len);
    return std::filesystem::path(buffer);
}

bool FallbackLaunchDetectedBrowser(const std::wstring& targetUrl) {
    const std::filesystem::path selfPath = GetCurrentExePath();
    const auto browsers = burl::Win32Integration::DetectInstalledBrowsers();

    for (const auto& browser : browsers) {
        if (browser.key == "burl") {
            continue;
        }
        if (!selfPath.empty()) {
            std::error_code ec;
            if (std::filesystem::equivalent(selfPath, browser.exe_path, ec)) {
                continue;
            }
        }
        if (burl::Win32Integration::LaunchBrowser(browser.exe_path, L"", targetUrl)) {
            return true;
        }
    }
    return false;
}

}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR lpCmdLine, int nCmdShow) {
    (void)hInstance;
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nCmdShow;

    int numArgs = 0;
    LPWSTR* szArgList = CommandLineToArgvW(GetCommandLineW(), &numArgs);

    if (szArgList != nullptr && numArgs > 1) {
        std::wstring arg1 = szArgList[1];
        LocalFree(szArgList);

        if (arg1 == L"--register") {
            return burl::Win32Integration::RegisterAsDefaultBrowser() ? 0 : 1;
        }

        if (arg1 == L"--settings") {
            return burl::SettingsWindow::Run();
        }

        if (arg1.empty()) {
            return burl::SettingsWindow::Run();
        }

        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        auto config = burl::ConfigParser::LoadConfig();

        bool launched = false;
        if (config.has_value()) {
            launched = burl::Router::RouteAndLaunch(*config, arg1);
        }
        if (!launched) {
            launched = FallbackLaunchDetectedBrowser(arg1);
        }

        if (SUCCEEDED(hr)) {
            CoUninitialize();
        }

        if (!launched) {
            MessageBoxW(nullptr, L"Could not find or launch any installed browser for this link.", L"burl Error", MB_OK | MB_ICONERROR);
            return 1;
        }

        return 0;
    }

    if (szArgList != nullptr) {
        LocalFree(szArgList);
    }

    return burl::SettingsWindow::Run();
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)lpCmdLine;
    return wWinMain(hInstance, hPrevInstance, GetCommandLineW(), nCmdShow);
}
