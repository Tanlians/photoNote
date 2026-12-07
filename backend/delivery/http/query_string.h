#ifndef IMAGENOTE_DELIVERY_HTTP_QUERY_STRING_H_
#define IMAGENOTE_DELIVERY_HTTP_QUERY_STRING_H_

#include <map>
#include <string>
#include <string_view>

#include "shared/result.h"

namespace imagenote {

// Parses an application/x-www-form-urlencoded query string. Empty values are
// allowed; empty keys, duplicate keys and malformed percent escapes are
// rejected. Keys/values are percent-decoded; '+' becomes a space.
Result<std::map<std::string, std::string>> ParseQueryString(std::string_view query);

}  // namespace imagenote

#endif  // IMAGENOTE_DELIVERY_HTTP_QUERY_STRING_H_
