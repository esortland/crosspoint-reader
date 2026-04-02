#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <random>
#include <vector>

namespace {

constexpr uint16_t kPageWidth = 480;
constexpr uint16_t kPageHeight = 800;
constexpr uint16_t kDisplayWidth = 800;
constexpr uint16_t kDisplayHeight = 480;
constexpr size_t kDisplayWidthBytes = kDisplayWidth / 8;
constexpr size_t kFrameBufferSize = kDisplayWidthBytes * kDisplayHeight;

struct RenderStats {
  uint64_t checksum = 0;
  uint32_t pixelCounts[4] = {0, 0, 0, 0};
};

void expect(const bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAILED: " << message << '\n';
    std::exit(1);
  }
}

RenderStats legacyRender(const std::vector<uint8_t>& pageBuffer) {
  RenderStats stats;
  const size_t planeSize = (static_cast<size_t>(kPageWidth) * kPageHeight + 7) / 8;
  const uint8_t* plane1 = pageBuffer.data();
  const uint8_t* plane2 = pageBuffer.data() + planeSize;
  const size_t colBytes = (kPageHeight + 7) / 8;
  std::vector<uint8_t> bwBuffer(kFrameBufferSize, 0xFF);
  std::vector<uint8_t> lsbBuffer(kFrameBufferSize, 0x00);
  std::vector<uint8_t> msbBuffer(kFrameBufferSize, 0x00);

  auto drawPixel = [](std::vector<uint8_t>& buffer, const int x, const int y, const bool state) {
    const int phyX = y;
    const int phyY = kDisplayHeight - 1 - x;
    const size_t byteIndex = static_cast<size_t>(phyY) * kDisplayWidthBytes + (phyX / 8);
    const uint8_t bitPosition = 7 - (phyX % 8);
    if (state) {
      buffer[byteIndex] &= ~(1U << bitPosition);
    } else {
      buffer[byteIndex] |= 1U << bitPosition;
    }
  };

  auto getPixelValue = [&](uint16_t x, uint16_t y) -> uint8_t {
    const size_t colIndex = kPageWidth - 1 - x;
    const size_t byteInCol = y / 8;
    const size_t bitInByte = 7 - (y % 8);
    const size_t byteOffset = colIndex * colBytes + byteInCol;
    const uint8_t bit1 = (plane1[byteOffset] >> bitInByte) & 1;
    const uint8_t bit2 = (plane2[byteOffset] >> bitInByte) & 1;
    return (bit1 << 1) | bit2;
  };

  for (uint16_t y = 0; y < kPageHeight; ++y) {
    for (uint16_t x = 0; x < kPageWidth; ++x) {
      const uint8_t pv = getPixelValue(x, y);
      stats.pixelCounts[pv]++;
      if (pv >= 1) {
        drawPixel(bwBuffer, x, y, true);
      }
    }
  }

  for (uint16_t y = 0; y < kPageHeight; ++y) {
    for (uint16_t x = 0; x < kPageWidth; ++x) {
      if (getPixelValue(x, y) == 1) {
        drawPixel(lsbBuffer, x, y, false);
      }
    }
  }

  for (uint16_t y = 0; y < kPageHeight; ++y) {
    for (uint16_t x = 0; x < kPageWidth; ++x) {
      const uint8_t pv = getPixelValue(x, y);
      if (pv == 1 || pv == 2) {
        drawPixel(msbBuffer, x, y, false);
      }
      if (pv >= 1) {
        drawPixel(bwBuffer, x, y, true);
      }
    }
  }

  auto checksumBuffer = [](const std::vector<uint8_t>& buffer) {
    uint64_t sum = 0;
    for (uint8_t value : buffer) {
      sum = (sum * 131ULL) + value;
    }
    return sum;
  };

  stats.checksum = checksumBuffer(bwBuffer) ^ (checksumBuffer(lsbBuffer) << 1U) ^ (checksumBuffer(msbBuffer) << 2U);
  return stats;
}

RenderStats optimizedRender(const std::vector<uint8_t>& pageBuffer) {
  RenderStats stats;
  const size_t planeSize = (static_cast<size_t>(kPageWidth) * kPageHeight + 7) / 8;
  const uint8_t* plane1 = pageBuffer.data();
  const uint8_t* plane2 = pageBuffer.data() + planeSize;
  const size_t colBytes = (kPageHeight + 7) / 8;

  std::vector<uint8_t> bwBuffer(kFrameBufferSize, 0xFF);
  std::vector<uint8_t> lsbBuffer(kFrameBufferSize, 0x00);
  std::vector<uint8_t> msbBuffer(kFrameBufferSize, 0x00);

  for (uint16_t x = 0; x < kPageWidth; ++x) {
    const size_t colIndex = kPageWidth - 1 - x;
    const size_t colBase = colIndex * colBytes;
    const uint16_t phyY = kDisplayHeight - 1 - x;

    for (size_t byteInCol = 0; byteInCol < colBytes; ++byteInCol) {
      const uint8_t bits1 = plane1[colBase + byteInCol];
      const uint8_t bits2 = plane2[colBase + byteInCol];
      const uint16_t baseY = static_cast<uint16_t>(byteInCol * 8);

      for (uint8_t bit = 0; bit < 8 && static_cast<uint16_t>(baseY + bit) < kPageHeight; ++bit) {
        const uint16_t y = baseY + bit;
        const uint16_t phyX = y;
        const size_t byteIndex = static_cast<size_t>(phyY) * kDisplayWidthBytes + (phyX / 8);
        const uint8_t bitPosition = 7 - (phyX % 8);
        const uint8_t pv = (((bits1 >> (7 - bit)) & 1U) << 1U) | ((bits2 >> (7 - bit)) & 1U);
        stats.pixelCounts[pv]++;

        if (pv >= 1) {
          bwBuffer[byteIndex] &= ~(1U << bitPosition);
        }
        if (pv == 1) {
          lsbBuffer[byteIndex] |= 1U << bitPosition;
        }
        if (pv == 1 || pv == 2) {
          msbBuffer[byteIndex] |= 1U << bitPosition;
        }
      }
    }
  }

  auto checksumBuffer = [](const std::vector<uint8_t>& buffer) {
    uint64_t sum = 0;
    for (uint8_t value : buffer) {
      sum = (sum * 131ULL) + value;
    }
    return sum;
  };

  stats.checksum = checksumBuffer(bwBuffer) ^ (checksumBuffer(lsbBuffer) << 1U) ^ (checksumBuffer(msbBuffer) << 2U);
  return stats;
}

}  // namespace

int main() {
  const size_t planeSize = (static_cast<size_t>(kPageWidth) * kPageHeight + 7) / 8;
  std::vector<uint8_t> pageBuffer(planeSize * 2, 0);

  std::mt19937 rng(42);
  std::uniform_int_distribution<int> dist(0, 255);
  for (uint8_t& byte : pageBuffer) {
    byte = static_cast<uint8_t>(dist(rng));
  }

  constexpr int kIterations = 3;

  RenderStats legacyStats;
  const auto legacyStart = std::chrono::steady_clock::now();
  for (int i = 0; i < kIterations; ++i) {
    legacyStats = legacyRender(pageBuffer);
  }
  const auto legacyEnd = std::chrono::steady_clock::now();

  RenderStats optimizedStats;
  const auto optimizedStart = std::chrono::steady_clock::now();
  for (int i = 0; i < kIterations; ++i) {
    optimizedStats = optimizedRender(pageBuffer);
  }
  const auto optimizedEnd = std::chrono::steady_clock::now();

  for (int i = 0; i < 4; ++i) {
    expect(legacyStats.pixelCounts[i] == optimizedStats.pixelCounts[i], "pixel histograms should match");
  }
  expect(legacyStats.checksum == optimizedStats.checksum, "render buffers should match");

  const auto legacyMicros = std::chrono::duration_cast<std::chrono::microseconds>(legacyEnd - legacyStart).count();
  const auto optimizedMicros =
      std::chrono::duration_cast<std::chrono::microseconds>(optimizedEnd - optimizedStart).count();

  std::cout << "XTC 2-bit render microbenchmark\n";
  std::cout << "  iterations: " << kIterations << '\n';
  std::cout << "  legacy time (us): " << legacyMicros << '\n';
  std::cout << "  optimized time (us): " << optimizedMicros << '\n';
  std::cout << "  pixel histogram: [" << optimizedStats.pixelCounts[0] << ", " << optimizedStats.pixelCounts[1] << ", "
            << optimizedStats.pixelCounts[2] << ", " << optimizedStats.pixelCounts[3] << "]\n";
  std::cout << "  optimized checksum: " << optimizedStats.checksum << '\n';
  return 0;
}
