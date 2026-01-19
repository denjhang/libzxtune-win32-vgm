/**
 * @file
 * @brief Stub implementations for excluded IO providers
 */

#define FILE_TAG F0008002

#include <io/api.h>
#include <strings/template.h>
#include <error_tools.h>

namespace IO
{
  class ProvidersEnumerator;

  // Stub for file provider registration (we'll use direct file access instead)
  void RegisterFileProvider(ProvidersEnumerator& /*enumerator*/)
  {
    // File provider excluded - console player uses direct file paths
  }

  // Stub for filename template creation
  Strings::Template::Ptr CreateFilenameTemplate(const String& nameTemplate)
  {
    // Return simple template that just returns the input string
    return Strings::Template::Create(nameTemplate);
  }
}
