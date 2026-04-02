#pragma once
#include <HalStorage.h>

#include <string>

/**
 * HTTP client utility for fetching content and downloading files.
 * Wraps NetworkClientSecure and HTTPClient for HTTPS requests.
 */
class HttpDownloader {
 public:
  struct ProgressCallback {
    void* ctx;
    void (*fn)(void* ctx, size_t downloaded, size_t total);

    constexpr ProgressCallback() : ctx(nullptr), fn(nullptr) {}
    constexpr ProgressCallback(void* callbackCtx, void (*callbackFn)(void*, size_t, size_t))
        : ctx(callbackCtx), fn(callbackFn) {}

    void report(size_t downloaded, size_t total) const {
      if (fn) {
        fn(ctx, downloaded, total);
      }
    }

    explicit operator bool() const { return fn != nullptr; }
  };

  struct AbortCallback {
    void* ctx;
    bool (*fn)(void* ctx);

    constexpr AbortCallback() : ctx(nullptr), fn(nullptr) {}
    constexpr AbortCallback(void* callbackCtx, bool (*callbackFn)(void*)) : ctx(callbackCtx), fn(callbackFn) {}

    bool shouldAbort() const { return fn && fn(ctx); }
    explicit operator bool() const { return fn != nullptr; }
  };

  enum DownloadError {
    OK = 0,
    HTTP_ERROR,
    FILE_ERROR,
    ABORTED,
  };

  /**
   * Fetch text content from a URL.
   * @param url The URL to fetch
   * @param outContent The fetched content (output)
   * @return true if fetch succeeded, false on error
   */
  static bool fetchUrl(const std::string& url, std::string& outContent);

  static bool fetchUrl(const std::string& url, Stream& stream);
  static DownloadError fetchUrlToStream(const std::string& url, Stream& stream, AbortCallback abort = AbortCallback());

  /**
   * Download a file to the SD card.
   * @param url The URL to download
   * @param destPath The destination path on SD card
   * @param progress Optional progress callback
   * @return DownloadError indicating success or failure type
   */
  static DownloadError downloadToFile(const std::string& url, const std::string& destPath,
                                      ProgressCallback progress = ProgressCallback(),
                                      AbortCallback abort = AbortCallback());
};
