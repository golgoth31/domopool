#pragma once

#include <FS.h>
#include <FSImpl.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <vector>

extern int hostSpiiffsOpenCalls;
extern bool hostSpiiffsNullOpen;
extern int hostSpiiffsWriteMode;
extern int hostSpiiffsCloseCalls;
extern size_t hostSpiiffsWritten;

class HostFileImpl : public fs::FileImpl {
public:
  size_t write(const uint8_t *buf, size_t size) override {
    size_t accepted = size;
    if (hostSpiiffsWriteMode == 1) {
      accepted = 0;
    } else if (hostSpiiffsWriteMode == 2 && size > 0) {
      accepted = size - 1;
    }
    _data.insert(_data.end(), buf, buf + accepted);
    _position += accepted;
    hostSpiiffsWritten += accepted;
    return accepted;
  }

  int read(uint8_t *buf, size_t size) override {
    size_t available = _data.size() - _position;
    size_t count = std::min(size, available);
    std::memcpy(buf, _data.data() + _position, count);
    _position += count;
    return static_cast<int>(count);
  }

  void flush() override {}
  bool seek(uint32_t pos, SeekMode mode) override {
    size_t next = pos;
    if (mode == SeekCur) next = _position + pos;
    if (mode == SeekEnd) next = _data.size() + pos;
    if (next > _data.size()) return false;
    _position = next;
    return true;
  }
  size_t position() const override { return _position; }
  size_t size() const override { return _data.size(); }
  bool truncate(uint32_t size) override {
    _data.resize(size);
    _position = std::min(_position, _data.size());
    return true;
  }
  void close() override { ++hostSpiiffsCloseCalls; }
  const char *name() const override { return "fw.bin"; }
  const char *fullName() const override { return "/fw.bin"; }
  bool isFile() const override { return true; }
  bool isDirectory() const override { return false; }

private:
  std::vector<uint8_t> _data;
  size_t _position = 0;
};

class SPIFFSClass : public fs::FS {
public:
  SPIFFSClass() : fs::FS(fs::FSImplPtr()) {}
  int beginCalls = 0;
  bool lastFormat = false;
  bool beginResult = true;
  bool begin(bool format = false) {
    ++beginCalls;
    lastFormat = format;
    return beginResult;
  }

  File open(const char *, const char *) { return openFile(); }
  File open(const String &, const char *) { return openFile(); }

private:
  File openFile() {
    ++hostSpiiffsOpenCalls;
    if (hostSpiiffsNullOpen) return File();
    return File(std::make_shared<HostFileImpl>());
  }
};

extern SPIFFSClass SPIFFS;
