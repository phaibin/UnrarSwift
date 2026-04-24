#include "unrar_bridge.h"

#include <clocale>
#include <cstring>
#include <mutex>
#include <string>

#include "rar.hpp"

namespace {

constexpr size_t kDefaultErrorBufferSize = 256;

void initializeLocale() {
  static std::once_flag once;
  std::call_once(once, [] {
    setlocale(LC_ALL, "");
  });
}

void writeError(char *buffer, size_t bufferSize, int32_t code, const std::string &fallback = "") {
  if (buffer == nullptr || bufferSize == 0) {
    return;
  }

  const char *message = fallback.empty() ? unrar_error_description(code) : fallback.c_str();
  std::strncpy(buffer, message, bufferSize - 1);
  buffer[bufferSize - 1] = '\0';
}

struct ArchiveHandle {
  HANDLE handle = nullptr;

  ~ArchiveHandle() {
    if (handle != nullptr) {
      RARCloseArchive(handle);
    }
  }
};

int32_t openArchive(const char *archivePath,
                    const char *password,
                    unsigned int mode,
                    ArchiveHandle &archive,
                    char *errorBuffer,
                    size_t errorBufferSize) {
  initializeLocale();

  if (archivePath == nullptr || archivePath[0] == '\0') {
    writeError(errorBuffer, errorBufferSize, ERAR_EOPEN, "Archive path is empty.");
    return ERAR_EOPEN;
  }

  RAROpenArchiveDataEx openData{};
  openData.ArcName = const_cast<char *>(archivePath);
  openData.OpenMode = mode;

  archive.handle = RAROpenArchiveEx(&openData);
  if (archive.handle == nullptr) {
    writeError(errorBuffer, errorBufferSize, static_cast<int32_t>(openData.OpenResult));
    return static_cast<int32_t>(openData.OpenResult);
  }

  if (password != nullptr && password[0] != '\0') {
    RARSetPassword(archive.handle, const_cast<char *>(password));
  }

  return ERAR_SUCCESS;
}

uint64_t combineSize(unsigned int low, unsigned int high) {
  return (static_cast<uint64_t>(high) << 32) | static_cast<uint64_t>(low);
}

bool pathsEqual(const char *lhs, const char *rhs) {
  return lhs != nullptr && rhs != nullptr && std::strcmp(lhs, rhs) == 0;
}

}  // namespace

int32_t unrar_list_entries(const char *archive_path,
                           const char *password,
                           unrar_entry_callback_t callback,
                           void *context,
                           char *error_buffer,
                           size_t error_buffer_size) {
  if (error_buffer != nullptr && error_buffer_size > 0) {
    error_buffer[0] = '\0';
  }

  ArchiveHandle archive;
  int32_t openCode = openArchive(
      archive_path,
      password,
      RAR_OM_LIST,
      archive,
      error_buffer,
      error_buffer_size == 0 ? kDefaultErrorBufferSize : error_buffer_size);
  if (openCode != ERAR_SUCCESS) {
    return openCode;
  }

  while (true) {
    RARHeaderDataEx header{};
    int32_t readCode = RARReadHeaderEx(archive.handle, &header);
    if (readCode == ERAR_END_ARCHIVE) {
      return ERAR_SUCCESS;
    }
    if (readCode != ERAR_SUCCESS) {
      writeError(error_buffer, error_buffer_size, readCode);
      return readCode;
    }

    if (callback != nullptr) {
      unrar_entry_info_t entry{};
      entry.path = header.FileName;
      entry.compressed_size = combineSize(header.PackSize, header.PackSizeHigh);
      entry.uncompressed_size = combineSize(header.UnpSize, header.UnpSizeHigh);
      entry.flags = header.Flags;
      callback(&entry, context);
    }

    int32_t processCode = RARProcessFile(archive.handle, RAR_SKIP, nullptr, nullptr);
    if (processCode != ERAR_SUCCESS) {
      writeError(error_buffer, error_buffer_size, processCode);
      return processCode;
    }
  }
}

int32_t unrar_extract_all(const char *archive_path,
                          const char *destination_path,
                          const char *password,
                          char *error_buffer,
                          size_t error_buffer_size) {
  if (error_buffer != nullptr && error_buffer_size > 0) {
    error_buffer[0] = '\0';
  }

  ArchiveHandle archive;
  int32_t openCode = openArchive(
      archive_path,
      password,
      RAR_OM_EXTRACT,
      archive,
      error_buffer,
      error_buffer_size == 0 ? kDefaultErrorBufferSize : error_buffer_size);
  if (openCode != ERAR_SUCCESS) {
    return openCode;
  }

  while (true) {
    RARHeaderDataEx header{};
    int32_t readCode = RARReadHeaderEx(archive.handle, &header);
    if (readCode == ERAR_END_ARCHIVE) {
      return ERAR_SUCCESS;
    }
    if (readCode != ERAR_SUCCESS) {
      writeError(error_buffer, error_buffer_size, readCode);
      return readCode;
    }

    int32_t processCode = RARProcessFile(
        archive.handle,
        RAR_EXTRACT,
        const_cast<char *>(destination_path),
        nullptr);
    if (processCode != ERAR_SUCCESS) {
      writeError(error_buffer, error_buffer_size, processCode);
      return processCode;
    }
  }
}

int32_t unrar_extract_entry(const char *archive_path,
                            const char *entry_path,
                            const char *destination_path,
                            const char *password,
                            char *error_buffer,
                            size_t error_buffer_size) {
  if (error_buffer != nullptr && error_buffer_size > 0) {
    error_buffer[0] = '\0';
  }

  if (entry_path == nullptr || entry_path[0] == '\0') {
    writeError(error_buffer, error_buffer_size, ERAR_BAD_DATA, "Entry path is empty.");
    return ERAR_BAD_DATA;
  }

  ArchiveHandle archive;
  int32_t openCode = openArchive(
      archive_path,
      password,
      RAR_OM_EXTRACT,
      archive,
      error_buffer,
      error_buffer_size == 0 ? kDefaultErrorBufferSize : error_buffer_size);
  if (openCode != ERAR_SUCCESS) {
    return openCode;
  }

  while (true) {
    RARHeaderDataEx header{};
    int32_t readCode = RARReadHeaderEx(archive.handle, &header);
    if (readCode == ERAR_END_ARCHIVE) {
      writeError(error_buffer, error_buffer_size, ERAR_BAD_DATA, "Requested entry was not found in the archive.");
      return ERAR_BAD_DATA;
    }
    if (readCode != ERAR_SUCCESS) {
      writeError(error_buffer, error_buffer_size, readCode);
      return readCode;
    }

    int32_t processCode = RAR_SKIP;
    if (pathsEqual(header.FileName, entry_path)) {
      processCode = RAR_EXTRACT;
    }

    int32_t result = RARProcessFile(
        archive.handle,
        processCode,
        const_cast<char *>(destination_path),
        nullptr);
    if (result != ERAR_SUCCESS) {
      writeError(error_buffer, error_buffer_size, result);
      return result;
    }

    if (processCode == RAR_EXTRACT) {
      return ERAR_SUCCESS;
    }
  }
}

const char *unrar_error_description(int32_t code) {
  switch (code) {
    case ERAR_SUCCESS:
      return "Success.";
    case ERAR_END_ARCHIVE:
      return "Reached end of archive.";
    case ERAR_NO_MEMORY:
      return "Not enough memory.";
    case ERAR_BAD_DATA:
      return "Archive data is corrupted.";
    case ERAR_BAD_ARCHIVE:
      return "Invalid RAR archive.";
    case ERAR_UNKNOWN_FORMAT:
      return "Unknown archive format.";
    case ERAR_EOPEN:
      return "Failed to open archive.";
    case ERAR_ECREATE:
      return "Failed to create output file.";
    case ERAR_ECLOSE:
      return "Failed to close archive.";
    case ERAR_EREAD:
      return "Failed to read archive.";
    case ERAR_EWRITE:
      return "Failed to write extracted data.";
    case ERAR_SMALL_BUF:
      return "Provided buffer is too small.";
    case ERAR_UNKNOWN:
      return "Unknown unrar error.";
    case ERAR_MISSING_PASSWORD:
      return "Password is required.";
    case ERAR_EREFERENCE:
      return "Reference target is missing.";
    case ERAR_BAD_PASSWORD:
      return "Password is invalid.";
    case ERAR_LARGE_DICT:
      return "Dictionary size is too large for the current build.";
    default:
      return "Unrecognized unrar error.";
  }
}
