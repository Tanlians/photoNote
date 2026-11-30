#ifndef IMAGENOTE_PLATFORM_MYSQL_MYSQL_TYPES_H_
#define IMAGENOTE_PLATFORM_MYSQL_MYSQL_TYPES_H_

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace imagenote {

// Prepared-statement parameter. std::nullptr_t maps to SQL NULL.
using MySqlParam = std::variant<std::nullptr_t, int64_t, uint64_t, double, std::string>;

struct MySqlField {
  std::string name;
  std::string value;
  bool is_null = false;
};

struct MySqlRow {
  std::vector<MySqlField> fields;
};

struct MySqlResult {
  std::vector<MySqlRow> rows;
  uint64_t affected_rows = 0;
  uint64_t last_insert_id = 0;
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_MYSQL_MYSQL_TYPES_H_
