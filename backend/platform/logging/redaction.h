#ifndef IMAGENOTE_PLATFORM_LOGGING_REDACTION_H_
#define IMAGENOTE_PLATFORM_LOGGING_REDACTION_H_

#include <string>
#include <string_view>

namespace imagenote {

// Case-insensitive check against the sensitive key list: password, token,
// access_token, refresh_token, authorization, cookie, set-cookie, secret,
// session.
bool IsSensitiveKey(std::string_view key);

// Escapes newline, carriage return, tab, backslash, and control bytes so the
// result can be embedded in a single log line. Control bytes render as \xNN
// with lowercase hex digits.
std::string EscapeLogValue(std::string_view value);

// Returns "***" for sensitive keys; otherwise returns EscapeLogValue(value).
std::string RedactValue(std::string_view key, std::string_view value);

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_LOGGING_REDACTION_H_
