/**
 * @file
 * @brief Stub implementations for excluded LHA and RAR decoders
 */

#define FILE_TAG F0008001

#include <binary/container.h>
#include <formats/archived.h>
#include <formats/packed.h>
#include <error_tools.h>
#include <string>

namespace Formats
{
  namespace Packed
  {
    namespace Lha
    {
      // Stub for LHA raw data decoding
      Binary::Container::Ptr DecodeRawData(const Binary::Container& /*input*/,
                                            const std::string& /*method*/,
                                            uint64_t /*size*/)
      {
        throw Error(THIS_LINE, FromStdString("LHA support not included"));
      }

      Binary::Container::Ptr DecodeRawDataAtLeast(const Binary::Container& /*input*/,
                                                    const std::string& /*method*/,
                                                    uint64_t /*size*/)
      {
        throw Error(THIS_LINE, FromStdString("LHA support not included"));
      }
    }

    // Stub for RAR decoder creation
    Decoder::Ptr CreateRarDecoder()
    {
      // Return null pointer - RAR not supported
      return Decoder::Ptr();
    }
  }

  namespace Archived
  {
    // Stub for RAR decoder creation
    Decoder::Ptr CreateRarDecoder()
    {
      // Return null pointer - RAR not supported
      return Decoder::Ptr();
    }

    // Stub for LHA decoder creation
    Decoder::Ptr CreateLhaDecoder()
    {
      // Return null pointer - LHA not supported
      return Decoder::Ptr();
    }
  }
}
