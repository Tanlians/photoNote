#ifndef IMAGENOTE_PLATFORM_CONFIG_KEY_VALUE_FILE_H_
#define IMAGENOTE_PLATFORM_CONFIG_KEY_VALUE_FILE_H_

#include <filesystem>
#include <string>
#include <vector>

#include "shared/result.h"

namespace imagenote {

struct KeyValueEntry {
  std::string key;
  std::string value;
  int line_number = 0;
};

// Generic flat key=value reader for module-specific configuration files.
// Supports full-line '#' comments, surrounding whitespace trimming and
// duplicate-key detection. It deliberately does not know any business schema;
// callers validate keys and values.
Result<std::vector<KeyValueEntry>> LoadKeyValueFile(const std::filesystem::path& path);

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_CONFIG_KEY_VALUE_FILE_H_
