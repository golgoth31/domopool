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

using HostFiles = std::map<std::string, std::shared_ptr<std::vector<uint8_t>>>;

class HostDirImpl : public fs::DirImpl {
public:
  explicit HostDirImpl(const HostFiles &files) : _files(files), _it(_files.end()) {}
  fs::FileImplPtr openFile(fs::OpenMode, fs::AccessMode) override {
    if (_it == _files.end()) return fs::FileImplPtr();
    return std::make_shared<HostFileImpl>(_it->second, _it->first);
  }
  const char *fileName() override { return _it->first.c_str(); }
  size_t fileSize() override { return _it->second->size(); }
  bool isFile() const override { return true; }
  bool isDirectory() const override { return false; }
  bool next() override {
    _it = _started ? std::next(_it) : _files.begin();
    _started = true;
    return _it != _files.end();
  }
  bool rewind() override {
    _started = false;
    return true;
  }

private:
  HostFiles _files;
  HostFiles::iterator _it;
  bool _started = false;
};

// Only directory listing goes through the FS implementation layer.
class HostFSImpl : public fs::FSImpl {
public:
  HostFiles files;
  bool setConfig(const fs::FSConfig &) override { return true; }
  bool begin() override { return true; }
  void end() override {}
  bool format() override { return false; }
  bool info(fs::FSInfo &) override { return false; }
  fs::FileImplPtr open(const char *, fs::OpenMode, fs::AccessMode) override {
    return fs::FileImplPtr();
  }
  bool exists(const char *path) override { return files.count(path) != 0; }
  fs::DirImplPtr openDir(const char *) override {
    return std::make_shared<HostDirImpl>(files);
  }
  bool rename(const char *, const char *) override { return false; }
  bool remove(const char *) override { return false; }
  bool mkdir(const char *) override { return false; }
  bool rmdir(const char *) override { return false; }
  bool stat(const char *, fs::FSStat *) override { return false; }
};

class SPIFFSClass : public fs::FS {
public:
  SPIFFSClass() : SPIFFSClass(std::make_shared<HostFSImpl>()) {}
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
  explicit SPIFFSClass(std::shared_ptr<HostFSImpl> impl)
      : fs::FS(impl), files(impl->files) {}

  File openFile(const char *path, const char *mode) {
    if (std::strcmp(path, "/") == 0) {
      return File(std::make_shared<HostFileImpl>(
                      std::make_shared<std::vector<uint8_t>>(), "/"),
                  this);
    }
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

  HostFiles &files;
};

extern SPIFFSClass SPIFFS;
