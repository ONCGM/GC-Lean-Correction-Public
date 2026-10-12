#pragma once
#include "core/correction.h"
#include <map>
namespace lean::preview
{
enum class Severity
{
    note,
    warning,
    error
};
struct Message
{
    std::size_t line{};
    Severity severity{};
    std::string description;
};
struct Diagnostics
{
    std::vector<Message> messages;
    std::map<std::size_t, std::string> critical;
    std::map<std::size_t, Severity> severity;
    std::vector<std::size_t> extra_lines;
};
const char *severity_name(Severity);
Diagnostics diagnostic_rows(const Result &);
} // namespace lean::preview
