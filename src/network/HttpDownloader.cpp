#include "HttpDownloader.h"

#include <HTTPClient.h>
#include <Logging.h>
#include <NetworkClient.h>
#include <NetworkClientSecure.h>
#include <StreamString.h>
#include <base64.h>
#include <freertos/task.h>

#include <cstring>
#include <memory>
#include <utility>

#include "CrossPointSettings.h"
#include "util/UrlUtils.h"

namespace {
constexpr size_t HTTP_BUFFER_SIZE = 1024;

std::unique_ptr<NetworkClient> createClientForUrl(const std::string& url) {
  if (UrlUtils::isHttpsUrl(url)) {
    auto* secureClient = new NetworkClientSecure();
    secureClient->setInsecure();
    return std::unique_ptr<NetworkClient>(secureClient);
  }

  return std::make_unique<NetworkClient>();
}

void applyCommonHeaders(HTTPClient& http) {
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.addHeader("User-Agent", "CrossPoint-ESP32-" CROSSPOINT_VERSION);

  if (strlen(SETTINGS.opdsUsername) > 0 && strlen(SETTINGS.opdsPassword) > 0) {
    std::string credentials = std::string(SETTINGS.opdsUsername) + ":" + SETTINGS.opdsPassword;
    String encoded = base64::encode(credentials.c_str());
    http.addHeader("Authorization", "Basic " + encoded);
  }
}

HttpDownloader::DownloadError streamHttpBody(HTTPClient& http, Print& out,
                                             const HttpDownloader::ProgressCallback progress,
                                             const HttpDownloader::AbortCallback abort, size_t& downloaded,
                                             size_t& contentLength) {
  downloaded = 0;
  const int64_t reportedLength = http.getSize();
  contentLength = reportedLength > 0 ? static_cast<size_t>(reportedLength) : 0;
  uint8_t buffer[HTTP_BUFFER_SIZE];
  NetworkClient* stream = http.getStreamPtr();

  while (http.connected() || stream->available()) {
    if (abort.shouldAbort()) {
      return HttpDownloader::ABORTED;
    }

    const size_t available = stream->available();
    if (available == 0) {
      vTaskDelay(1);
      continue;
    }

    size_t toRead = std::min(available, sizeof(buffer));
    if (contentLength > 0) {
      const size_t remaining = contentLength - downloaded;
      if (remaining == 0) {
        break;
      }
      toRead = std::min(toRead, remaining);
    }

    const int readCount = stream->readBytes(buffer, toRead);
    if (readCount <= 0) {
      vTaskDelay(1);
      continue;
    }

    const size_t written = out.write(buffer, static_cast<size_t>(readCount));
    if (written != static_cast<size_t>(readCount)) {
      return HttpDownloader::FILE_ERROR;
    }

    downloaded += written;
    if (progress) {
      progress.report(downloaded, contentLength);
    }

    if (contentLength > 0 && downloaded >= contentLength) {
      break;
    }
  }

  if (abort.shouldAbort()) {
    return HttpDownloader::ABORTED;
  }

  if (contentLength > 0 && downloaded != contentLength) {
    return HttpDownloader::HTTP_ERROR;
  }

  if (contentLength == 0 && downloaded == 0) {
    return HttpDownloader::HTTP_ERROR;
  }

  return HttpDownloader::OK;
}
}  // namespace

bool HttpDownloader::fetchUrl(const std::string& url, Stream& outContent) {
  return fetchUrlToStream(url, outContent) == OK;
}

bool HttpDownloader::fetchUrl(const std::string& url, std::string& outContent) {
  StreamString stream;
  if (fetchUrlToStream(url, stream) != OK) {
    return false;
  }
  outContent = stream.c_str();
  return true;
}

HttpDownloader::DownloadError HttpDownloader::fetchUrlToStream(const std::string& url, Stream& outContent,
                                                               AbortCallback abort) {
  auto client = createClientForUrl(url);
  HTTPClient http;

  LOG_DBG("HTTP", "Fetching: %s", url.c_str());

  http.begin(*client, url.c_str());
  applyCommonHeaders(http);

  const int httpCode = http.GET();
  if (httpCode != HTTP_CODE_OK) {
    LOG_ERR("HTTP", "Fetch failed: %d", httpCode);
    http.end();
    return HTTP_ERROR;
  }

  size_t downloaded = 0;
  size_t contentLength = 0;
  const DownloadError result = streamHttpBody(http, outContent, ProgressCallback(), abort, downloaded, contentLength);
  http.end();

  if (result == OK) {
    LOG_DBG("HTTP", "Fetch success: %zu bytes", downloaded);
  }
  return result;
}

HttpDownloader::DownloadError HttpDownloader::downloadToFile(const std::string& url, const std::string& destPath,
                                                             ProgressCallback progress, AbortCallback abort) {
  auto client = createClientForUrl(url);
  HTTPClient http;

  LOG_DBG("HTTP", "Downloading: %s", url.c_str());
  LOG_DBG("HTTP", "Destination: %s", destPath.c_str());

  http.begin(*client, url.c_str());
  applyCommonHeaders(http);

  const int httpCode = http.GET();
  if (httpCode != HTTP_CODE_OK) {
    LOG_ERR("HTTP", "Download failed: %d", httpCode);
    http.end();
    return HTTP_ERROR;
  }

  const int64_t reportedLength = http.getSize();
  const size_t contentLength = reportedLength > 0 ? static_cast<size_t>(reportedLength) : 0;
  if (contentLength > 0) {
    LOG_DBG("HTTP", "Content-Length: %zu", contentLength);
  } else {
    LOG_DBG("HTTP", "Content-Length: unknown");
  }

  const std::string tempPath = destPath + ".part";
  if (Storage.exists(tempPath.c_str())) {
    Storage.remove(tempPath.c_str());
  }

  // Open file for writing
  FsFile file;
  if (!Storage.openFileForWrite("HTTP", tempPath.c_str(), file)) {
    LOG_ERR("HTTP", "Failed to open file for writing");
    http.end();
    return FILE_ERROR;
  }

  size_t downloaded = 0;
  size_t streamedContentLength = 0;
  const DownloadError streamResult = streamHttpBody(http, file, progress, abort, downloaded, streamedContentLength);
  file.close();
  http.end();

  if (streamResult == ABORTED) {
    Storage.remove(tempPath.c_str());
    return ABORTED;
  }
  if (streamResult != OK) {
    Storage.remove(tempPath.c_str());
    return streamResult;
  }

  LOG_DBG("HTTP", "Downloaded %zu bytes", downloaded);

  if (contentLength == 0 && downloaded == 0) {
    LOG_ERR("HTTP", "Download failed: no data received");
    Storage.remove(tempPath.c_str());
    return HTTP_ERROR;
  }

  // Verify download size if known
  if (contentLength > 0 && downloaded != contentLength) {
    LOG_ERR("HTTP", "Size mismatch: got %zu, expected %zu", downloaded, contentLength);
    Storage.remove(tempPath.c_str());
    return HTTP_ERROR;
  }

  if (Storage.exists(destPath.c_str())) {
    LOG_ERR("HTTP", "Destination already exists: %s", destPath.c_str());
    Storage.remove(tempPath.c_str());
    return FILE_ERROR;
  }

  if (!Storage.rename(tempPath.c_str(), destPath.c_str())) {
    LOG_ERR("HTTP", "Failed to finalize download: %s", destPath.c_str());
    Storage.remove(tempPath.c_str());
    return FILE_ERROR;
  }

  return OK;
}
