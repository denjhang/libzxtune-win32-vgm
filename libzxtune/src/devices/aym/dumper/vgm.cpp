/**
 * @file vgm.cpp
 * @brief VGM dumper implementation for ZXTune
 */

//local includes
#include "dump_builder.h"
//std includes
#include <algorithm>
#include <iterator>
#include <cstring>
//boost includes
#include <boost/make_shared.hpp>
#include <boost/range/end.hpp>

namespace
{
  using namespace Devices::AYM;

  // VGM command codes (same as vgm_writer.cpp)
  const uint8_t VGM_CMD_AY8910_REG = 0xA0;
  const uint8_t VGM_CMD_DELAY_WORD = 0x61;
  const uint8_t VGM_CMD_DELAY_60HZ = 0x62;
  const uint8_t VGM_CMD_DELAY_50HZ = 0x63;
  const uint8_t VGM_CMD_END = 0x66;

  const uint32_t DELAY_60HZ = 735;
  const uint32_t DELAY_50HZ = 882;

  // Helper function to write UTF-16LE string
  inline void WriteUTF16LE(Dump& data, const String& str)
  {
    for (String::const_iterator it = str.begin(); it != str.end(); ++it)
    {
      // Simple ASCII to UTF-16LE conversion
      data.push_back(static_cast<uint8_t>(*it));
      data.push_back(0x00);
    }
    // Null terminator
    data.push_back(0x00);
    data.push_back(0x00);
  }

  // Helper function to write little-endian values
  inline void WriteLE32(Dump& data, uint32_t value)
  {
    data.push_back((value >> 0) & 0xFF);
    data.push_back((value >> 8) & 0xFF);
    data.push_back((value >> 16) & 0xFF);
    data.push_back((value >> 24) & 0xFF);
  }

  inline void WriteLE16(Dump& data, uint16_t value)
  {
    data.push_back((value >> 0) & 0xFF);
    data.push_back((value >> 8) & 0xFF);
  }

  class VGMDumpBuilder : public FramedDumpBuilder
  {
  public:
    VGMDumpBuilder(uint32_t clockFreq, uint32_t sampleRate,
                   const String& title = String(),
                   const String& author = String(),
                   uint_t loopFrame = 0,
                   const String& format = String(),
                   const String& date = String())
      : clockFreq_(clockFreq)
      , sampleRate_(sampleRate)
      , totalSamples_(0)
      , loopSamples_(0)
      , samplesPerFrame_(sampleRate / 50)  // 50Hz frame rate (PAL)
      , title_(title)
      , author_(author)
      , loopFrame_(loopFrame)
      , format_(format)
      , date_(date)
      , currentFrame_(0)
      , loopOffsetPosition_(0)
    {
    }

    virtual void Initialize()
    {
      // VGM v1.51 header size = 0x100 bytes
      Data.resize(0x100, 0);

      // 0x00: "Vgm " identifier
      Data[0x00] = 'V';
      Data[0x01] = 'g';
      Data[0x02] = 'm';
      Data[0x03] = ' ';

      // 0x08: Version (v1.51 = 0x00000151)
      Data[0x08] = 0x51;
      Data[0x09] = 0x01;
      Data[0x0A] = 0x00;
      Data[0x0B] = 0x00;

      // 0x24: Recording rate (sample rate)
      Data[0x24] = (sampleRate_ >> 0) & 0xFF;
      Data[0x25] = (sampleRate_ >> 8) & 0xFF;
      Data[0x26] = (sampleRate_ >> 16) & 0xFF;
      Data[0x27] = (sampleRate_ >> 24) & 0xFF;

      // 0x74: AY8910 clock frequency
      Data[0x74] = (clockFreq_ >> 0) & 0xFF;
      Data[0x75] = (clockFreq_ >> 8) & 0xFF;
      Data[0x76] = (clockFreq_ >> 16) & 0xFF;
      Data[0x77] = (clockFreq_ >> 24) & 0xFF;

      // 0x78: AY8910 chip type (0x00 = AY-3-8910)
      Data[0x78] = 0x00;

      // 0x79: AY8910 flags
      Data[0x79] = 0x00;

      // 0x34: VGM data offset (relative to 0x34)
      // Data starts at 0x100, so offset = 0x100 - 0x34 = 0xCC
      Data[0x34] = 0xCC;
      Data[0x35] = 0x00;
      Data[0x36] = 0x00;
      Data[0x37] = 0x00;
    }

    virtual void GetResult(Dump& result) const
    {
      // Create a copy of the data
      result = Data;

      // Build GD3 tag if we have metadata
      Dump gd3;
      if (!title_.empty() || !author_.empty())
      {
        // GD3 header
        gd3.push_back('G');
        gd3.push_back('d');
        gd3.push_back('3');
        gd3.push_back(' ');

        // Version 1.00
        WriteLE32(gd3, 0x00000100);

        // Reserve space for length (will update later)
        size_t lengthPos = gd3.size();
        WriteLE32(gd3, 0);

        // Determine system name based on format
        String systemName;
        if (!format_.empty())
        {
          String formatLower = format_;
          // Simple lowercase conversion (assumes ASCII)
          for (size_t i = 0; i < formatLower.size(); ++i)
          {
            if (formatLower[i] >= 'A' && formatLower[i] <= 'Z')
              formatLower[i] = formatLower[i] + ('a' - 'A');
          }

          // Check for SAM Coupe formats
          if (formatLower.find(FromStdString("sam")) != String::npos)
          {
            systemName = FromStdString("SAM Coupe");
          }
          else
          {
            systemName = FromStdString("ZX Spectrum");
          }
        }
        else
        {
          systemName = FromStdString("ZX Spectrum");
        }

        // Track name (English)
        WriteUTF16LE(gd3, title_);
        // Track name (Japanese) - empty
        WriteUTF16LE(gd3, String());
        // Game name (English) - "ZXTune"
        WriteUTF16LE(gd3, FromStdString("ZXTune"));
        // Game name (Japanese) - empty
        WriteUTF16LE(gd3, String());
        // System name (English) - "ZX Spectrum" or "SAM Coupe"
        WriteUTF16LE(gd3, systemName);
        // System name (Japanese) - empty
        WriteUTF16LE(gd3, String());
        // Track author (English)
        WriteUTF16LE(gd3, author_);
        // Track author (Japanese) - empty
        WriteUTF16LE(gd3, String());
        // Release date
        WriteUTF16LE(gd3, date_);
        // Converted by - "Denjhang"
        WriteUTF16LE(gd3, FromStdString("Denjhang"));
        // Notes - "libzxtune vgm mod by Claude & Denjhang 20260118"
        WriteUTF16LE(gd3, FromStdString("libzxtune vgm mod by Claude & Denjhang 20260118"));

        // Update GD3 length (excluding header)
        uint32_t gd3Length = gd3.size() - 12;
        gd3[lengthPos + 0] = (gd3Length >> 0) & 0xFF;
        gd3[lengthPos + 1] = (gd3Length >> 8) & 0xFF;
        gd3[lengthPos + 2] = (gd3Length >> 16) & 0xFF;
        gd3[lengthPos + 3] = (gd3Length >> 24) & 0xFF;
      }

      // Append GD3 tag before EOF
      if (!gd3.empty())
      {
        // GD3 offset is relative to 0x14
        uint32_t gd3Offset = result.size() - 0x14;
        result[0x14] = (gd3Offset >> 0) & 0xFF;
        result[0x15] = (gd3Offset >> 8) & 0xFF;
        result[0x16] = (gd3Offset >> 16) & 0xFF;
        result[0x17] = (gd3Offset >> 24) & 0xFF;

        result.insert(result.end(), gd3.begin(), gd3.end());
      }

      // Update file header at the end
      // 0x04: EOF offset (relative to 0x04)
      uint32_t eofOffset = result.size() - 0x04;
      result[0x04] = (eofOffset >> 0) & 0xFF;
      result[0x05] = (eofOffset >> 8) & 0xFF;
      result[0x06] = (eofOffset >> 16) & 0xFF;
      result[0x07] = (eofOffset >> 24) & 0xFF;

      // 0x18: Total samples
      result[0x18] = (totalSamples_ >> 0) & 0xFF;
      result[0x19] = (totalSamples_ >> 8) & 0xFF;
      result[0x1A] = (totalSamples_ >> 16) & 0xFF;
      result[0x1B] = (totalSamples_ >> 24) & 0xFF;

      // 0x1C: Loop offset (relative to 0x1C) - if loop exists
      if (loopOffsetPosition_ > 0 && loopFrame_ > 0)
      {
        uint32_t loopOffset = loopOffsetPosition_ - 0x1C;
        result[0x1C] = (loopOffset >> 0) & 0xFF;
        result[0x1D] = (loopOffset >> 8) & 0xFF;
        result[0x1E] = (loopOffset >> 16) & 0xFF;
        result[0x1F] = (loopOffset >> 24) & 0xFF;

        // 0x20: Loop sample count
        result[0x20] = (loopSamples_ >> 0) & 0xFF;
        result[0x21] = (loopSamples_ >> 8) & 0xFF;
        result[0x22] = (loopSamples_ >> 16) & 0xFF;
        result[0x23] = (loopSamples_ >> 24) & 0xFF;
      }
    }

    virtual void WriteFrame(uint_t framesPassed, const Registers& /*state*/, const Registers& update)
    {
      Dump frame;
      frame.reserve(framesPassed * 3 + 3 * Registers::TOTAL + 1);

      // Check if we've reached the loop point
      if (loopFrame_ > 0 && currentFrame_ <= loopFrame_ && (currentFrame_ + framesPassed) > loopFrame_)
      {
        // Mark loop position
        loopOffsetPosition_ = Data.size() + 0x100;  // 0x100 = header size
        loopSamples_ = totalSamples_ + (loopFrame_ - currentFrame_) * samplesPerFrame_;
      }

      // Write delay if frames were skipped
      if (framesPassed > 0)
      {
        uint32_t delaySamples = framesPassed * samplesPerFrame_;
        WriteOptimizedDelay(frame, delaySamples);
        totalSamples_ += delaySamples;
      }

      // Write register changes
      for (Registers::IndicesIterator it(update); it; ++it)
      {
        Registers::Index reg = *it;
        uint8_t value = update[reg];

        // Write AY8910 register command: 0xA0 aa dd
        frame.push_back(VGM_CMD_AY8910_REG);
        frame.push_back(static_cast<uint8_t>(reg));
        frame.push_back(value);
      }

      // Append frame data to main data
      Data.insert(Data.end(), frame.begin(), frame.end());

      // Update current frame counter
      currentFrame_ += framesPassed;
    }

  private:
    void WriteOptimizedDelay(Dump& data, uint32_t samples)
    {
      while (samples > 0)
      {
        if (samples == DELAY_60HZ)
        {
          data.push_back(VGM_CMD_DELAY_60HZ);
          samples = 0;
        }
        else if (samples == DELAY_50HZ)
        {
          data.push_back(VGM_CMD_DELAY_50HZ);
          samples = 0;
        }
        else if (samples <= 16)
        {
          data.push_back(0x70 + (samples - 1));
          samples = 0;
        }
        else
        {
          uint16_t delayAmount = (samples > 0xFFFF) ? 0xFFFF : static_cast<uint16_t>(samples);
          data.push_back(VGM_CMD_DELAY_WORD);
          data.push_back((delayAmount >> 0) & 0xFF);
          data.push_back((delayAmount >> 8) & 0xFF);
          samples -= delayAmount;
        }
      }
    }

  private:
    Dump Data;
    uint32_t clockFreq_;
    uint32_t sampleRate_;
    mutable uint32_t totalSamples_;
    mutable uint32_t loopSamples_;
    uint32_t samplesPerFrame_;
    String title_;
    String author_;
    uint_t loopFrame_;
    String format_;
    String date_;
    uint_t currentFrame_;
    mutable uint32_t loopOffsetPosition_;
  };

  // Simple dumper parameters implementation
  class SimpleDumperParams : public DumperParameters
  {
  public:
    SimpleDumperParams()
      : frameDuration_(20000)  // 20ms
      , optimization_(NORMAL)
    {
    }

    virtual Time::Microseconds FrameDuration() const
    {
      return frameDuration_;
    }

    virtual Optimization OptimizationLevel() const
    {
      return optimization_;
    }

  private:
    Time::Microseconds frameDuration_;
    Optimization optimization_;
  };
}

namespace Devices
{
  namespace AYM
  {
    // Factory function to create VGM dumper
    Dumper::Ptr CreateVGMDumper(uint32_t clockFreq, uint32_t sampleRate,
                                const String& title, const String& author, uint_t loopFrame,
                                const String& format, const String& date)
    {
      const FramedDumpBuilder::Ptr builder = boost::make_shared<VGMDumpBuilder>(
          clockFreq, sampleRate, title, author, loopFrame, format, date);
      const DumperParameters::Ptr params = boost::make_shared<SimpleDumperParams>();
      return CreateDumper(params, builder);
    }
  }
}
