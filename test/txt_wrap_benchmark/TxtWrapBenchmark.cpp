#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

size_t clampToUtf8Boundary(const std::string& text, const size_t start, const size_t candidateEnd, const size_t limit) {
  size_t end = std::min(candidateEnd, limit);
  if (end >= limit) {
    return limit;
  }
  while (end > start && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) {
    end--;
  }
  if (end == start) {
    end = std::min(start + 1, limit);
    while (end < limit && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) {
      end++;
    }
  }
  return end;
}

size_t nextUtf8Boundary(const std::string& text, const size_t pos, const size_t limit) {
  size_t next = std::min(pos + 1, limit);
  while (next < limit && (static_cast<unsigned char>(text[next]) & 0xC0) == 0x80) {
    next++;
  }
  return next;
}

struct Measure {
  size_t calls = 0;

  int operator()(std::string_view text) {
    calls++;
    int width = 0;
    for (size_t i = 0; i < text.size();) {
      width++;
      i++;
      while (i < text.size() && (static_cast<unsigned char>(text[i]) & 0xC0) == 0x80) {
        i++;
      }
    }
    return width;
  }
};

std::vector<std::string> legacyWrap(const std::string& line, const int viewportWidth, Measure& measure) {
  std::vector<std::string> out;
  std::string remaining = line;
  while (!remaining.empty()) {
    const int lineWidth = measure(remaining);
    if (lineWidth <= viewportWidth) {
      out.push_back(remaining);
      break;
    }

    size_t breakPos = remaining.length();
    while (breakPos > 0 && measure(std::string_view(remaining.data(), breakPos)) > viewportWidth) {
      const size_t spacePos = remaining.rfind(' ', breakPos - 1);
      if (spacePos != std::string::npos && spacePos > 0) {
        breakPos = spacePos;
      } else {
        breakPos--;
        while (breakPos > 0 && (remaining[breakPos] & 0xC0) == 0x80) {
          breakPos--;
        }
      }
    }

    if (breakPos == 0) {
      breakPos = nextUtf8Boundary(remaining, 0, remaining.size());
    }
    out.push_back(remaining.substr(0, breakPos));
    size_t skipChars = breakPos;
    if (breakPos < remaining.length() && remaining[breakPos] == ' ') {
      skipChars++;
    }
    remaining.erase(0, skipChars);
  }
  return out;
}

std::vector<std::string> optimizedWrap(const std::string& line, const int viewportWidth, Measure& measure) {
  std::vector<std::string> out;
  std::string remaining = line;
  std::string measuredText;
  measuredText.reserve(line.size());

  while (!remaining.empty()) {
    const int lineWidth = measure(remaining);
    if (lineWidth <= viewportWidth) {
      out.push_back(remaining);
      break;
    }

    size_t low = 1;
    size_t high = remaining.size();
    size_t bestFit = 0;
    while (low <= high) {
      const size_t midpoint = low + (high - low) / 2;
      const size_t candidateEnd = clampToUtf8Boundary(remaining, 0, midpoint, remaining.size());
      measuredText.assign(remaining, 0, candidateEnd);
      if (measure(measuredText) <= viewportWidth) {
        bestFit = candidateEnd;
        low = midpoint + 1;
      } else {
        if (midpoint == 0) {
          break;
        }
        high = midpoint - 1;
      }
    }

    size_t breakPos = bestFit;
    if (breakPos > 0) {
      const size_t spacePos = remaining.rfind(' ', breakPos - 1);
      if (spacePos != std::string::npos && spacePos > 0) {
        breakPos = spacePos;
      }
    }
    if (breakPos == 0) {
      breakPos = nextUtf8Boundary(remaining, 0, remaining.size());
    }

    out.push_back(remaining.substr(0, breakPos));
    size_t skipChars = breakPos;
    if (breakPos < remaining.length() && remaining[breakPos] == ' ') {
      skipChars++;
    }
    remaining.erase(0, skipChars);
  }

  return out;
}

void expect(const bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAILED: " << message << '\n';
    std::exit(1);
  }
}

}  // namespace

int main() {
  std::string sample =
      "CrossPoint reader benchmark text mixes ordinary prose, numbers like 1234567890, and UTF-8 words such as "
      "cafe, naive, resume, and uber so the wrap loop has to keep backing up to valid boundaries without repeatedly "
      "scanning almost the whole line from scratch. ";
  std::string line;
  for (int i = 0; i < 20; i++) {
    line += sample;
  }

  constexpr int kViewportWidth = 48;
  constexpr int kIterations = 200;

  Measure legacyMeasure;
  const auto legacyStart = std::chrono::steady_clock::now();
  std::vector<std::string> legacyLines;
  for (int i = 0; i < kIterations; i++) {
    legacyLines = legacyWrap(line, kViewportWidth, legacyMeasure);
  }
  const auto legacyEnd = std::chrono::steady_clock::now();

  Measure optimizedMeasure;
  const auto optimizedStart = std::chrono::steady_clock::now();
  std::vector<std::string> optimizedLines;
  for (int i = 0; i < kIterations; i++) {
    optimizedLines = optimizedWrap(line, kViewportWidth, optimizedMeasure);
  }
  const auto optimizedEnd = std::chrono::steady_clock::now();

  expect(legacyLines.size() == optimizedLines.size(), "wrap strategies should produce the same line count");

  const auto legacyMicros = std::chrono::duration_cast<std::chrono::microseconds>(legacyEnd - legacyStart).count();
  const auto optimizedMicros =
      std::chrono::duration_cast<std::chrono::microseconds>(optimizedEnd - optimizedStart).count();

  std::cout << "TXT wrap microbenchmark\n";
  std::cout << "  iterations: " << kIterations << '\n';
  std::cout << "  line count: " << optimizedLines.size() << '\n';
  std::cout << "  legacy width calls: " << legacyMeasure.calls << '\n';
  std::cout << "  optimized width calls: " << optimizedMeasure.calls << '\n';
  std::cout << "  legacy time (us): " << legacyMicros << '\n';
  std::cout << "  optimized time (us): " << optimizedMicros << '\n';
  return 0;
}
