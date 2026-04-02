#pragma once

#include <HalStorage.h>

class Print;
class ZipEntryInput;

class PngToBmpConverter {
  static bool pngFileToBmpStreamInternal(FsFile& pngFile, Print& bmpOut, int targetWidth, int targetHeight, bool oneBit,
                                         bool crop = true);
  static bool pngInputToBmpStreamInternal(ZipEntryInput& pngInput, Print& bmpOut, int targetWidth, int targetHeight,
                                          bool oneBit, bool crop = true);

 public:
  static bool pngFileToBmpStream(FsFile& pngFile, Print& bmpOut, bool crop = true);
  static bool pngInputToBmpStream(ZipEntryInput& pngInput, Print& bmpOut, bool crop = true);
  static bool pngFileToBmpStreamWithSize(FsFile& pngFile, Print& bmpOut, int targetMaxWidth, int targetMaxHeight);
  static bool pngInputToBmpStreamWithSize(ZipEntryInput& pngInput, Print& bmpOut, int targetMaxWidth,
                                          int targetMaxHeight);
  static bool pngFileTo1BitBmpStreamWithSize(FsFile& pngFile, Print& bmpOut, int targetMaxWidth, int targetMaxHeight);
  static bool pngInputTo1BitBmpStreamWithSize(ZipEntryInput& pngInput, Print& bmpOut, int targetMaxWidth,
                                              int targetMaxHeight);
};
