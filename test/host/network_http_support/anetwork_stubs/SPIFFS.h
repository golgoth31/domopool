#pragma once
#include <FS.h>

extern int hostSpiiffsOpenCalls;

class SPIFFSClass : public fs::FS {
public:
  SPIFFSClass() : fs::FS(fs::FSImplPtr()) {}
  bool begin(bool = false) { return true; }
  File open(const char *, const char *) {
    ++hostSpiiffsOpenCalls;
    return File();
  }
  File open(const String &, const char *) {
    ++hostSpiiffsOpenCalls;
    return File();
  }
};

extern SPIFFSClass SPIFFS;
