#pragma once
#include <HalStorage.h>

#include <cstring>
#include <iostream>
#include <limits>

namespace serialization {

// Coalesces many small writes into few file writes. Every HalFile::write takes the
// storage mutex and enters the SD driver, so writing page data field by field
// dominated chapter indexing. The caller owns the buffer and must check flush().
class BufferedFileWriter {
 public:
  BufferedFileWriter(FsFile& file, uint8_t* buffer, const size_t capacity)
      : file_(file), buffer_(buffer), capacity_(capacity) {}
  BufferedFileWriter(const BufferedFileWriter&) = delete;
  BufferedFileWriter& operator=(const BufferedFileWriter&) = delete;

  size_t write(const void* data, const size_t len) {
    if (!ok_) return 0;
    if (used_ + len > capacity_ && !flush()) return 0;
    if (len >= capacity_) {
      ok_ = file_.write(static_cast<const uint8_t*>(data), len) == len;
      return ok_ ? len : 0;
    }
    memcpy(buffer_ + used_, data, len);
    used_ += len;
    return len;
  }

  bool flush() {
    if (ok_ && used_ > 0) {
      ok_ = file_.write(buffer_, used_) == used_;
    }
    used_ = 0;
    return ok_;
  }

 private:
  FsFile& file_;
  uint8_t* buffer_;
  size_t capacity_;
  size_t used_ = 0;
  bool ok_ = true;
};

template <typename T>
static bool tryWritePod(BufferedFileWriter& writer, const T& value) {
  return writer.write(&value, sizeof(T)) == sizeof(T);
}

static bool tryWriteString(BufferedFileWriter& writer, const std::string& s) {
  const uint32_t len = static_cast<uint32_t>(s.size());
  return tryWritePod(writer, len) && (len == 0 || writer.write(s.data(), len) == len);
}
template <typename T>
static void writePod(std::ostream& os, const T& value) {
  os.write(reinterpret_cast<const char*>(&value), sizeof(T));
}

template <typename T>
static void writePod(FsFile& file, const T& value) {
  file.write(reinterpret_cast<const uint8_t*>(&value), sizeof(T));
}

template <typename T>
static bool tryWritePod(FsFile& file, const T& value) {
  return file.write(reinterpret_cast<const uint8_t*>(&value), sizeof(T)) == sizeof(T);
}

template <typename T>
static void readPod(std::istream& is, T& value) {
  is.read(reinterpret_cast<char*>(&value), sizeof(T));
}

template <typename T>
static void readPod(FsFile& file, T& value) {
  file.read(reinterpret_cast<uint8_t*>(&value), sizeof(T));
}

template <typename T>
static bool tryReadPod(FsFile& file, T& value) {
  return file.read(reinterpret_cast<uint8_t*>(&value), sizeof(T)) == sizeof(T);
}

static void writeString(std::ostream& os, const std::string& s) {
  const uint32_t len = s.size();
  writePod(os, len);
  os.write(s.data(), len);
}

static void writeString(FsFile& file, const std::string& s) {
  const uint32_t len = s.size();
  writePod(file, len);
  file.write(reinterpret_cast<const uint8_t*>(s.data()), len);
}

static bool tryWriteString(FsFile& file, const std::string& s) {
  const uint32_t len = s.size();
  return tryWritePod(file, len) && (len == 0 || file.write(reinterpret_cast<const uint8_t*>(s.data()), len) == len);
}

static void readString(std::istream& is, std::string& s) {
  uint32_t len;
  readPod(is, len);
  s.resize(len);
  is.read(&s[0], len);
}

static void readString(FsFile& file, std::string& s) {
  uint32_t len;
  readPod(file, len);
  s.resize(len);
  file.read(&s[0], len);
}

static bool tryReadString(FsFile& file, std::string& s) {
  uint32_t len = 0;
  if (!tryReadPod(file, len)) {
    return false;
  }
  if (static_cast<size_t>(len) > s.max_size() || len > static_cast<uint32_t>(std::numeric_limits<int>::max())) {
    return false;
  }
  s.resize(len);
  const int readLen = static_cast<int>(len);
  return len == 0 || file.read(&s[0], readLen) == readLen;
}
}  // namespace serialization
