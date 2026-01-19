/**
 * @file
 * @brief Stub implementations for excluded sound backends
 */

//library includes
#include <sound/backend_attrs.h>
#include <sound/backends/storage.h>

namespace Sound
{
  // Stub implementations for excluded system backends
  void RegisterOssBackend(BackendsStorage& storage)
  {
    storage.Register(FromStdString("oss"), "OSS backend", CAP_TYPE_SYSTEM);
  }

  void RegisterAlsaBackend(BackendsStorage& storage)
  {
    storage.Register(FromStdString("alsa"), "ALSA backend", CAP_TYPE_SYSTEM);
  }

  void RegisterDirectSoundBackend(BackendsStorage& storage)
  {
    storage.Register(FromStdString("dsound"), "DirectSound backend", CAP_TYPE_SYSTEM);
  }

  void RegisterWin32Backend(BackendsStorage& storage)
  {
    storage.Register(FromStdString("win32"), "Win32 backend", CAP_TYPE_SYSTEM);
  }

  void RegisterSdlBackend(BackendsStorage& storage)
  {
    storage.Register(FromStdString("sdl"), "SDL backend", CAP_TYPE_SYSTEM);
  }

  void RegisterAyLptBackend(BackendsStorage& storage)
  {
    storage.Register(FromStdString("aylpt"), "AyLpt backend", CAP_TYPE_HARDWARE);
  }

  // Stub implementations for excluded file backends
  void RegisterMp3Backend(BackendsStorage& storage)
  {
    storage.Register(FromStdString("mp3"), "MP3 backend", CAP_TYPE_FILE);
  }

  void RegisterOggBackend(BackendsStorage& storage)
  {
    storage.Register(FromStdString("ogg"), "OGG backend", CAP_TYPE_FILE);
  }

  void RegisterFlacBackend(BackendsStorage& storage)
  {
    storage.Register(FromStdString("flac"), "FLAC backend", CAP_TYPE_FILE);
  }
}
