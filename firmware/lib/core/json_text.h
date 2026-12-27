#pragma once
#include <stddef.h>

#include <functional>
#include <string>

// Reads JSON without building a tree: one call per value, with its path ("a.b.c"; array positions are left out; the outermost object is not given).
// Strings arrive without quotes or escapes; objects and arrays, as "{" and "[" before their contents.
// The text is modified in place, so that a long audio string needs no copy. Returns false if it is not valid;
// what came before the error has already been given.
enum class JsonType { Object, Array, String, Other };
using JsonValue = std::function<void(const char* path, JsonType type, char* value, size_t len)>;
bool json_walk(char* text, size_t len, const JsonValue& value);

std::string json_quote(const std::string& s);  // with its quotes
