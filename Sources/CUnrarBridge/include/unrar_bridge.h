#ifndef UNRAR_BRIDGE_H
#define UNRAR_BRIDGE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct unrar_entry_info {
  const char *path;
  uint64_t compressed_size;
  uint64_t uncompressed_size;
  uint32_t flags;
} unrar_entry_info_t;

enum {
  UNRAR_ENTRY_FLAG_ENCRYPTED = 0x04,
  UNRAR_ENTRY_FLAG_DIRECTORY = 0x20,
};

typedef void (*unrar_entry_callback_t)(const unrar_entry_info_t *entry, void *context);

int32_t unrar_list_entries(const char *archive_path,
                           const char *password,
                           unrar_entry_callback_t callback,
                           void *context,
                           char *error_buffer,
                           size_t error_buffer_size);

int32_t unrar_extract_all(const char *archive_path,
                          const char *destination_path,
                          const char *password,
                          char *error_buffer,
                          size_t error_buffer_size);

int32_t unrar_extract_entry(const char *archive_path,
                            const char *entry_path,
                            const char *destination_path,
                            const char *password,
                            char *error_buffer,
                            size_t error_buffer_size);

const char *unrar_error_description(int32_t code);

#ifdef __cplusplus
}
#endif

#endif
