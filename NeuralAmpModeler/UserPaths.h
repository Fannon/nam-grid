#pragma once
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#endif

// Per-user locations, following each platform's conventions:
// - settings: %APPDATA%\NAM Grid (Windows), ~/Library/Application Support/NAM Grid (macOS),
//   $XDG_CONFIG_HOME/nam-grid (Linux);
// - default library content: Documents/NAM Grid with NAM Captures, IRs and Presets.
// NAM_GRID_HOME replaces both roots (tests and portable setups), so nothing else on the
// machine is read or written.
namespace user_paths
{
inline std::filesystem::path FromUtf8(std::string_view text)
{ return std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(text.data()), text.size())); }
inline std::filesystem::path Environment(const char* name)
{
#ifdef _WIN32
  // The process environment, not this module's CRT copy, so a host or test can set it late.
  const std::wstring wide(name, name + std::char_traits<char>::length(name));
  wchar_t value[32768]{};
  const DWORD length = GetEnvironmentVariableW(wide.c_str(), value, 32768);
  return length > 0 && length < 32768 ? std::filesystem::path(value) : std::filesystem::path{};
#else
  const char* value = std::getenv(name);
  return value && *value ? FromUtf8(value) : std::filesystem::path{};
#endif
}
inline std::filesystem::path Home() { return Environment("NAM_GRID_HOME"); }
#ifdef _WIN32
inline std::filesystem::path KnownFolder(int id)
{
  wchar_t folder[MAX_PATH]{};
  return SUCCEEDED(SHGetFolderPathW(nullptr, id, nullptr, SHGFP_TYPE_CURRENT, folder)) ? std::filesystem::path(folder)
                                                                                      : std::filesystem::path{};
}
#endif
inline std::filesystem::path ConfigFolder()
{
  if (const auto home = Home(); !home.empty()) return home / "config";
#ifdef _WIN32
  const auto roaming = KnownFolder(CSIDL_APPDATA);
  return roaming.empty() ? roaming : roaming / "NAM Grid";
#elif defined(__APPLE__)
  const auto user = Environment("HOME");
  return user.empty() ? user : user / "Library" / "Application Support" / "NAM Grid";
#else
  if (const auto xdg = Environment("XDG_CONFIG_HOME"); !xdg.empty()) return xdg / "nam-grid";
  const auto user = Environment("HOME");
  return user.empty() ? user : user / ".config" / "nam-grid";
#endif
}
inline std::filesystem::path SettingsFile()
{
  const auto folder = ConfigFolder();
  return folder.empty() ? folder : folder / "settings.json";
}
inline std::filesystem::path ContentFolder()
{
  if (const auto home = Home(); !home.empty()) return home;
#ifdef _WIN32
  const auto documents = KnownFolder(CSIDL_PERSONAL);
#else
  const auto user = Environment("HOME");
  const auto documents = user.empty() ? user : user / "Documents";
#endif
  return documents.empty() ? documents : documents / "NAM Grid";
}
// Rebuildable data, such as the library index, belongs in the per-user cache folder:
// %LOCALAPPDATA%\NAM Grid (Windows), ~/Library/Caches/NAM Grid (macOS), $XDG_CACHE_HOME/nam-grid.
inline std::filesystem::path CacheFolder()
{
  if (const auto home = Home(); !home.empty()) return home / "cache";
#ifdef _WIN32
  const auto local = KnownFolder(CSIDL_LOCAL_APPDATA);
  return local.empty() ? local : local / "NAM Grid";
#elif defined(__APPLE__)
  const auto user = Environment("HOME");
  return user.empty() ? user : user / "Library" / "Caches" / "NAM Grid";
#else
  if (const auto xdg = Environment("XDG_CACHE_HOME"); !xdg.empty()) return xdg / "nam-grid";
  const auto user = Environment("HOME");
  return user.empty() ? user : user / ".cache" / "nam-grid";
#endif
}
inline std::filesystem::path IndexFile()
{
  const auto folder = CacheFolder();
  return folder.empty() ? folder : folder / "library-index.json";
}
inline std::filesystem::path ToneMapCacheFile()
{
  const auto folder = CacheFolder();
  return folder.empty() ? folder : folder / "tone-map-cache.json";
}
// Builds before the settings folder kept library.json in the local app-support folder.
inline std::filesystem::path LegacySettingsFile()
{
  if (!Home().empty()) return {};
#ifdef _WIN32
  const auto local = KnownFolder(CSIDL_LOCAL_APPDATA);
#elif defined(__APPLE__)
  const auto user = Environment("HOME");
  const auto local = user.empty() ? user : user / "Library" / "Application Support";
#else
  const std::filesystem::path local;
#endif
  return local.empty() ? local : local / "nam-grid" / "library.json";
}

// Largest UI scale percentage (from {100, 110, 125, 150, 175, 200}) whose scaled window
// fits inside the target monitor's work area (reserving window-chrome margin). Never shrinks below 100%.
inline int MaxFittingUiScalePercent(int baseWidth, int baseHeight, void* nativeWindow = nullptr)
{
#ifdef _WIN32
  RECT work{};
  bool haveWork = false;
  if (nativeWindow)
  {
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (HMONITOR mon = MonitorFromWindow(static_cast<HWND>(nativeWindow), MONITOR_DEFAULTTONEAREST);
        mon && GetMonitorInfoW(mon, &mi))
    {
      work = mi.rcWork;
      haveWork = true;
    }
  }
  if (!haveWork)
    haveWork = SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0) != 0;
  if (haveWork)
  {
    double dpiScale = 1.0;
    if (HDC dc = GetDC(nativeWindow ? static_cast<HWND>(nativeWindow) : nullptr))
    {
      const int dpi = GetDeviceCaps(dc, LOGPIXELSX);
      ReleaseDC(nativeWindow ? static_cast<HWND>(nativeWindow) : nullptr, dc);
      if (dpi > 0) dpiScale = static_cast<double>(dpi) / 96.0;
    }
    const double availW = static_cast<double>(work.right - work.left) / dpiScale;
    const double availH = static_cast<double>(work.bottom - work.top) / dpiScale;
    int best = 100;
    for (int pct : {100, 110, 125, 150, 175, 200})
    {
      const double s = static_cast<double>(pct) * 0.01;
      if (baseWidth * s <= availW && baseHeight * s + 48. <= availH) best = pct;
    }
    return best;
  }
#endif
  (void)baseWidth; (void)baseHeight; (void)nativeWindow;
  return 200;
}
} // namespace user_paths
