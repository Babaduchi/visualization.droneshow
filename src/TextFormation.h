#pragma once

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <limits>
#include <random>
#include <string>
#include <vector>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "third_party/stb_truetype.h"

struct FormationPoint
{
  float x{0.0f};
  float y{0.0f};
};

class UnicodeFormationFont
{
public:
  bool Load(const std::string& path)
  {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input)
      return false;
    const auto size = input.tellg();
    if (size <= 0)
      return false;
    m_data.resize(static_cast<size_t>(size));
    input.seekg(0);
    input.read(reinterpret_cast<char*>(m_data.data()), static_cast<std::streamsize>(size));
    return static_cast<bool>(input) && stbtt_InitFont(&m_font, m_data.data(), 0) != 0;
  }

  std::vector<FormationPoint> MakePoints(const std::string& utf8,
                                         int count,
                                         int alignment,
                                         uint32_t seed) const
  {
    const std::vector<uint32_t> codepoints = DecodeUtf8(utf8);
    const float fontScale = stbtt_ScaleForPixelHeight(&m_font, 32.0f);
    float penX = 0.0f;
    std::vector<FormationPoint> pixels;

    for (size_t index = 0; index < codepoints.size(); ++index)
    {
      const int codepoint = static_cast<int>(codepoints[index]);
      int width = 0, height = 0, xOffset = 0, yOffset = 0;
      unsigned char* bitmap = stbtt_GetCodepointBitmap(
          &m_font, fontScale, fontScale, codepoint, &width, &height, &xOffset, &yOffset);
      for (int y = 0; y < height; ++y)
      {
        for (int x = 0; x < width; ++x)
        {
          if (bitmap[y * width + x] >= 72)
            pixels.push_back({penX + xOffset + x + 0.5f, -(yOffset + y + 0.5f)});
        }
      }
      stbtt_FreeBitmap(bitmap, nullptr);

      int advance = 0, bearing = 0;
      stbtt_GetCodepointHMetrics(&m_font, codepoint, &advance, &bearing);
      penX += advance * fontScale;
      if (index + 1 < codepoints.size())
        penX += stbtt_GetCodepointKernAdvance(
                    &m_font, codepoint, static_cast<int>(codepoints[index + 1])) * fontScale;
    }

    if (pixels.empty())
      pixels.push_back({0.0f, 0.0f});

    float minX = std::numeric_limits<float>::max();
    float maxX = std::numeric_limits<float>::lowest();
    float minY = std::numeric_limits<float>::max();
    float maxY = std::numeric_limits<float>::lowest();
    for (const auto& point : pixels)
    {
      minX = std::min(minX, point.x); maxX = std::max(maxX, point.x);
      minY = std::min(minY, point.y); maxY = std::max(maxY, point.y);
    }
    const float width = std::max(1.0f, maxX - minX);
    const float height = std::max(1.0f, maxY - minY);
    const float scale = std::min(1.72f / width, 0.68f / height);
    const float centerX = (minX + maxX) * 0.5f;
    const float centerY = (minY + maxY) * 0.5f;
    const float alignmentOffset = alignment == 0 ? 0.55f : (alignment == 2 ? -0.55f : 0.0f);
    for (auto& point : pixels)
    {
      point.x = (point.x - centerX) * scale;
      point.y = (point.y - centerY) * scale + alignmentOffset;
    }

    std::mt19937 random(seed);
    std::shuffle(pixels.begin(), pixels.end(), random);
    std::uniform_real_distribution<float> noise(-0.0045f, 0.0045f);
    std::vector<FormationPoint> result;
    result.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i)
    {
      const FormationPoint point = pixels[static_cast<size_t>(i) % pixels.size()];
      result.push_back({point.x + noise(random), point.y + noise(random)});
    }
    return result;
  }

private:
  static std::vector<uint32_t> DecodeUtf8(const std::string& text)
  {
    std::vector<uint32_t> output;
    for (size_t index = 0; index < text.size();)
    {
      const uint8_t first = static_cast<uint8_t>(text[index]);
      uint32_t value = 0;
      size_t length = 0;
      if (first < 0x80) { value = first; length = 1; }
      else if ((first & 0xe0) == 0xc0) { value = first & 0x1f; length = 2; }
      else if ((first & 0xf0) == 0xe0) { value = first & 0x0f; length = 3; }
      else if ((first & 0xf8) == 0xf0) { value = first & 0x07; length = 4; }
      else { output.push_back(0xfffd); ++index; continue; }

      if (index + length > text.size()) { output.push_back(0xfffd); break; }
      bool valid = true;
      for (size_t part = 1; part < length; ++part)
      {
        const uint8_t next = static_cast<uint8_t>(text[index + part]);
        if ((next & 0xc0) != 0x80) { valid = false; break; }
        value = (value << 6) | (next & 0x3f);
      }
      const bool overlong = (length == 2 && value < 0x80) ||
                            (length == 3 && value < 0x800) ||
                            (length == 4 && value < 0x10000);
      if (!valid || overlong || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff))
      {
        output.push_back(0xfffd);
        ++index;
      }
      else
      {
        output.push_back(value);
        index += length;
      }
    }
    return output;
  }

  std::vector<unsigned char> m_data;
  stbtt_fontinfo m_font{};
};
