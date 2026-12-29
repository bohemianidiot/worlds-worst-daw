#define NOMINMAX
#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>

#include "Platform.h"

#pragma comment (lib, "dwmapi.lib")

namespace wwd::platform
{
bool animationsOn()
{
    BOOL on = TRUE;
    SystemParametersInfoW (SPI_GETCLIENTAREAANIMATION, 0, &on, 0);
    return on != FALSE;
}

bool transparencyOn()
{
    DWORD on = 1, size = sizeof (on);
    RegGetValueW (HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"EnableTransparency", RRF_RT_REG_DWORD, nullptr, &on, &size);
    return on != 0;
}

bool savingBattery()
{
    SYSTEM_POWER_STATUS status {};
    return GetSystemPowerStatus (&status) && status.SystemStatusFlag == 1;
}

bool readsPicturesLater() { return false; }

bool otherAppFullscreen()
{
    QUERY_USER_NOTIFICATION_STATE state {};
    return SUCCEEDED (SHQueryUserNotificationState (&state))
        && (state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_PRESENTATION_MODE || state == QUNS_BUSY);
}

void setDarkTitleBar (juce::ComponentPeer& peer, bool dark)
{
    // Windows 10 20H1+ and 11. Older builds reject the attribute and keep the light title bar.
    const BOOL value = dark;
    DwmSetWindowAttribute ((HWND) peer.getNativeHandle(), DWMWA_USE_IMMERSIVE_DARK_MODE, &value, sizeof (value));
}

void keepAbove (juce::ComponentPeer& window, juce::ComponentPeer& main)
{
    // Windows' "owned" window. Its owner destroys it, so the main window's native window must outlive it.
    SetWindowLongPtrW ((HWND) window.getNativeHandle(), GWLP_HWNDPARENT, (LONG_PTR) main.getNativeHandle());
}
} // namespace wwd::platform
