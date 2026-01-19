/**
*
* @file
*
* @brief  Windows implementation of tools
*
* @author vitamin.caig@gmail.com
*
**/

//library includes
#include <platform/tools.h>
//platform includes
#include <windows.h>

namespace
{
  HMODULE GetCurrentModule()
  {
    HMODULE res = NULL;
#if _WIN32_WINNT > 0x500
    ::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
      reinterpret_cast<LPCWSTR>(&GetCurrentModule), &res);
#endif
    return res;
  }
}

namespace Platform
{
  std::string GetCurrentImageFilename()
  {
    const HMODULE mod = GetCurrentModule();
    wchar_t buff[MAX_PATH + 1];
    const uint_t size = ::GetModuleFileNameW(mod, &buff[0], static_cast<DWORD>(MAX_PATH));
    buff[size] = 0;
    // Convert wide string to narrow string
    return ToStdString(std::wstring(buff));
  }
}
