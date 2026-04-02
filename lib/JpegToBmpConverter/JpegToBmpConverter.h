#pragma once

#include <HalStorage.h>

class Print;
class ZipEntryInput;

class JpegToBmpConverter {
  static unsigned char jpegReadCallback(unsigned char* pBuf, unsigned char buf_size,
                                        unsigned char* pBytes_actually_read, void* pCallback_data);
  static bool jpegStreamToBmpStreamInternal(void* inputCtx, int (*readFn)(void* ctx, void* buf, size_t count),
                                            Print& bmpOut, int targetWidth, int targetHeight, bool oneBit,
                                            bool crop = true);
  static bool jpegFileToBmpStreamInternal(FsFile& jpegFile, Print& bmpOut, int targetWidth, int targetHeight,
                                          bool oneBit, bool crop = true);
  static bool jpegInputToBmpStreamInternal(ZipEntryInput& jpegInput, Print& bmpOut, int targetWidth, int targetHeight,
                                           bool oneBit, bool crop = true);

 public:
  static bool jpegFileToBmpStream(FsFile& jpegFile, Print& bmpOut, bool crop = true);
  static bool jpegInputToBmpStream(ZipEntryInput& jpegInput, Print& bmpOut, bool crop = true);
  // Convert with custom target size (for thumbnails)
  static bool jpegFileToBmpStreamWithSize(FsFile& jpegFile, Print& bmpOut, int targetMaxWidth, int targetMaxHeight);
  static bool jpegInputToBmpStreamWithSize(ZipEntryInput& jpegInput, Print& bmpOut, int targetMaxWidth,
                                           int targetMaxHeight);
  // Convert to 1-bit BMP (black and white only, no grays) for fast home screen rendering
  static bool jpegFileTo1BitBmpStreamWithSize(FsFile& jpegFile, Print& bmpOut, int targetMaxWidth, int targetMaxHeight);
  static bool jpegInputTo1BitBmpStreamWithSize(ZipEntryInput& jpegInput, Print& bmpOut, int targetMaxWidth,
                                               int targetMaxHeight);
};
