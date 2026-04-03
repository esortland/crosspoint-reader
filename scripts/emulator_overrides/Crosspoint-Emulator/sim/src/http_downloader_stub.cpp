// CrossPoint benchmark emulator shim for HttpDownloader.
// Keeps the external Crosspoint-Emulator build aligned with current CrossPoint headers.
#include "network/HttpDownloader.h"

bool HttpDownloader::fetchUrl(const std::string& url, std::string& outContent) {
  (void)url;
  outContent.clear();
  return false;
}

bool HttpDownloader::fetchUrl(const std::string& url, Stream& stream) {
  (void)url;
  (void)stream;
  return false;
}

HttpDownloader::DownloadError HttpDownloader::fetchUrlToStream(const std::string& url, Stream& stream,
                                                               AbortCallback abort) {
  (void)url;
  (void)stream;
  if (abort.shouldAbort()) {
    return HttpDownloader::ABORTED;
  }
  return HttpDownloader::HTTP_ERROR;
}

HttpDownloader::DownloadError HttpDownloader::downloadToFile(const std::string& url,
                                                             const std::string& destPath,
                                                             ProgressCallback progress,
                                                             AbortCallback abort) {
  (void)url;
  (void)destPath;
  if (abort.shouldAbort()) {
    return HttpDownloader::ABORTED;
  }
  if (progress) {
    progress.report(0, 0);
  }
  return HttpDownloader::HTTP_ERROR;
}
