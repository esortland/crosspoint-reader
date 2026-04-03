#pragma once

#include <HalStorage.h>

#include <memory>
#include <string>
#include <vector>

struct FileInfo {
  String name;
  size_t size;
  bool isEpub;
  bool isDirectory;
};

class CrossPointWebServer {
 public:
  struct WsUploadStatus {
    bool inProgress = false;
    size_t received = 0;
    size_t total = 0;
    std::string filename;
    std::string lastCompleteName;
    size_t lastCompleteSize = 0;
    unsigned long lastCompleteAt = 0;
  };

  CrossPointWebServer() = default;
  ~CrossPointWebServer() = default;

  void begin() { running = true; }
  void stop() { running = false; }
  void handleClient() {}
  bool isRunning() const { return running; }
  WsUploadStatus getWsUploadStatus() const { return {}; }
  uint16_t getPort() const { return port; }

 private:
  bool running = false;
  uint16_t port = 80;
};
