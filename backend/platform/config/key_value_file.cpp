#include "platform/config/key_value_file.h"

#include <cctype>
#include <cstddef>
#include <fstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "shared/error.h"

namespace imagenote {
namespace {

std::string_view Trim(std::string_view text) {
  std::size_t begin = 0;
  while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
    ++begin;
  }
  std::size_t end = text.size();
  while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
    --end;
  }
  return text.substr(begin, end - begin);
}

Error FileError(std::string detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid configuration file", std::move(detail), ""};
}

}  // namespace

Result<std::vector<KeyValueEntry>> LoadKeyValueFile(const std::filesystem::path& path) {
  std::ifstream input(path);
  if (!input) {
    return Result<std::vector<KeyValueEntry>>::Err(FileError("cannot read " + path.string()));
  }

  std::vector<KeyValueEntry> entries;
  std::unordered_map<std::string, int> seen;
  std::string line;
  int line_number = 0;
  while (std::getline(input, line)) {
    ++line_number;
    const std::string_view trimmed = Trim(line);
    if (trimmed.empty() || trimmed.front() == '#') {
      continue;
    }
    const std::size_t separator = trimmed.find('=');
    if (separator == std::string_view::npos) {
      return Result<std::vector<KeyValueEntry>>::Err(
          FileError("line " + std::to_string(line_number) + ": missing '='"));
    }
    KeyValueEntry entry;
    entry.key = std::string(Trim(trimmed.substr(0, separator)));
    entry.value = std::string(Trim(trimmed.substr(separator + 1)));
    entry.line_number = line_number;
    if (entry.key.empty()) {
      return Result<std::vector<KeyValueEntry>>::Err(
          FileError("line " + std::to_string(line_number) + ": empty key"));
    }
    const auto inserted = seen.emplace(entry.key, line_number);
    if (!inserted.second) {
      return Result<std::vector<KeyValueEntry>>::Err(
          FileError("line " + std::to_string(line_number) + ": duplicate key '" + entry.key +
                    "' (first on line " + std::to_string(inserted.first->second) + ")"));
    }
    entries.push_back(std::move(entry));
  }
  if (input.bad()) {
    return Result<std::vector<KeyValueEntry>>::Err(FileError("Cannot read " + path.string()));
  }
  return Result<std::vector<KeyValueEntry>>::Ok(std::move(entries));
}

}  // namespace imagenote
