/**
 * @file
 * @brief Stub implementations for excluded player plugins
 */

namespace ZXTune
{
  template<class T>
  class PluginsRegistrator;

  class PlayerPlugin;

  // Stub implementation for XMP plugins (libxmp)
  void RegisterXMPPlugins(PluginsRegistrator<PlayerPlugin>& /*registrator*/)
  {
    // XMP plugins excluded - no registration
  }

  // Stub implementation for SID plugins (libsidplayfp)
  void RegisterSIDPlugins(PluginsRegistrator<PlayerPlugin>& /*registrator*/)
  {
    // SID plugins excluded - no registration
  }
}
