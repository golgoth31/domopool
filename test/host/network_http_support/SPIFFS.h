#pragma once

#include <FS.h>
#include <FSImpl.h>

#include <algorithm>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

extern int hostSpiiffsOpenCalls;
extern bool hostSpiiffsNullOpen;
extern int hostSpiiffsWriteMode;
extern int hostSpiiffsCloseCalls;
extern size_t hostSpiiffsWritten;
extern int hostSpiiffsRenameCalls;
extern int hostSpiiffsRemoveCalls;

class HostFileImpl : public fs::FileImpl {
public:
  HostFileImpl(std::shared_ptr<std::vector<uint8_t>> data, std::string path)
      : _data(std::move(data)), _path(std::move(path)) {}

  size_t write(const uint8_t *buf, size_t size) override {
    size_t accepted = size;
    if (hostSpiiffsWriteMode == 1) {
      accepted = 0;
    } else if (hostSpiiffsWriteMode == 2 && size > 0) {
      accepted = size - 1;
    }
    _data->insert(_data->end(), buf, buf + accepted);
    _position += accepted;
    hostSpiiffsWritten += accepted;
    return accepted;
  }

  int read(uint8_t *buf, size_t size) override {
    size_t available = _data->size() - _position;
    size_t count = std::min(size, available);
    std::memcpy(buf, _data->data() + _position, count);
    _position += count;
    return static_cast<int>(count);
  }

  void flush() override {}
  bool seek(uint32_t pos, SeekMode mode) override {
    size_t next = pos;
    if (mode == SeekCur) next = _position + pos;
    if (mode == SeekEnd) next = _data->size() + pos;
    if (next > _data->size()) return false;
    _position = next;
    return true;
  }
  size_t position() const override { return _position; }
  size_t size() const override { return _data->size(); }
  bool truncate(uint32_t size) override {
    _data->resize(size);
    _position = std::min(_position, _data->size());
    return true;
  }
  void close() override { ++hostSpiiffsCloseCalls; }
  const char *name() const override { return _path.c_str(); }
  const char *fullName() const override { return _path.c_str(); }
  bool isFile() const override { return true; }
  bool isDirectory() const override { return false; }

private:
  std::shared_ptr<std::vector<uint8_t>> _data;
  std::string _path;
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

  File open(const char *path, const char *mode) { return openFile(path, mode); }
  File open(const String &path, const char *mode) {
    return openFile(path.c_str(), mode);
  }

  bool exists(const char *path) const {
    return files.find(path) != files.end();
  }
  bool exists(const String &path) const { return exists(path.c_str()); }

  bool rename(const char *from, const char *to) {
    ++hostSpiiffsRenameCalls;
    lastRenameFrom = from;
    lastRenameTo = to;
    if (!renameResult) return false;
    if (renameFilter && !renameFilter(lastRenameFrom, lastRenameTo)) {
      return false;
    }
    auto source = files.find(from);
    if (source == files.end()) return false;
    if (files.find(to) != files.end()) return false;
    files[to] = source->second;
    files.erase(source);
    return true;
  }
  bool rename(const String &from, const String &to) {
    return rename(from.c_str(), to.c_str());
  }

  bool remove(const char *path) {
    ++hostSpiiffsRemoveCalls;
    lastRemovePath = path;
    if (!removeResult) return false;
    return files.erase(path) != 0;
  }
  bool remove(const String &path) { return remove(path.c_str()); }

  void resetFiles() {
    files.clear();
    lastOpenPath.clear();
    lastOpenMode.clear();
    lastRenameFrom.clear();
    lastRenameTo.clear();
    lastRemovePath.clear();
    renameResult = true;
    removeResult = true;
    renameFilter = nullptr;
  }

  void seedFile(const std::string &path, const std::string &contents) {
    files[path] = std::make_shared<std::vector<uint8_t>>(
        contents.begin(), contents.end());
  }

  bool hasFile(const std::string &path) const {
    return files.find(path) != files.end();
  }

  std::string fileContents(const std::string &path) const {
    auto file = files.find(path);
    if (file == files.end()) return std::string();
    return std::string(file->second->begin(), file->second->end());
  }

  size_t fileCount() const { return files.size(); }

  std::string lastOpenPath;
  std::string lastOpenMode;
  std::string lastRenameFrom;
  std::string lastRenameTo;
  std::string lastRemovePath;
  bool renameResult = true;
  bool removeResult = true;
  std::function<bool(const std::string &, const std::string &)> renameFilter;

private:
  File openFile(const char *path, const char *mode) {
    ++hostSpiiffsOpenCalls;
    lastOpenPath = path;
    lastOpenMode = mode;
    if (hostSpiiffsNullOpen) return File();

    std::shared_ptr<std::vector<uint8_t>> data;
    if (mode && mode[0] == 'w') {
      data = std::make_shared<std::vector<uint8_t>>();
      files[path] = data;
    } else {
      auto existing = files.find(path);
      if (existing == files.end()) return File();
      data = existing->second;
    }
    return File(std::make_shared<HostFileImpl>(data, path));
  }

  std::map<std::string, std::shared_ptr<std::vector<uint8_t>>> files;
};

extern SPIFFSClass SPIFFS;
