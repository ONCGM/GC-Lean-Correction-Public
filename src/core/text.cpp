#include "correction.h"

#include <charconv>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <utility>

namespace lean {
namespace {
void append_utf8(std::string& text, std::uint32_t codepoint)
{
    if (codepoint == 0 || codepoint > 0x10ffff ||
        (codepoint >= 0xd800 && codepoint <= 0xdfff))
        throw std::runtime_error("Invalid Unicode code point in input.");
    if (codepoint < 0x80) {
        text += static_cast<char>(codepoint);
    } else if (codepoint < 0x800) {
        text += static_cast<char>(0xc0 | (codepoint >> 6));
        text += static_cast<char>(0x80 | (codepoint & 0x3f));
    } else if (codepoint < 0x10000) {
        text += static_cast<char>(0xe0 | (codepoint >> 12));
        text += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
        text += static_cast<char>(0x80 | (codepoint & 0x3f));
    } else {
        text += static_cast<char>(0xf0 | (codepoint >> 18));
        text += static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f));
        text += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
        text += static_cast<char>(0x80 | (codepoint & 0x3f));
    }
}

void validate_utf8(std::string_view text)
{
    for (std::size_t i = 0; i < text.size();) {
        const auto first = static_cast<unsigned char>(text[i++]);
        std::uint32_t value = first;
        unsigned continuation = 0;
        std::uint32_t minimum = 0;
        if (first >= 0xc2 && first <= 0xdf) {
            continuation = 1; value = first & 0x1f; minimum = 0x80;
        } else if (first >= 0xe0 && first <= 0xef) {
            continuation = 2; value = first & 0x0f; minimum = 0x800;
        } else if (first >= 0xf0 && first <= 0xf4) {
            continuation = 3; value = first & 0x07; minimum = 0x10000;
        } else if (first >= 0x80 || first == 0) {
            throw std::runtime_error("Invalid UTF-8 (or UTF-16 without a BOM).");
        }
        if (continuation > text.size() - i)
            throw std::runtime_error("Truncated UTF-8 sequence.");
        for (unsigned j = 0; j < continuation; ++j) {
            const auto byte = static_cast<unsigned char>(text[i++]);
            if ((byte & 0xc0) != 0x80)
                throw std::runtime_error("Invalid UTF-8 continuation byte.");
            value = (value << 6) | (byte & 0x3f);
        }
        if (value < minimum || value > 0x10ffff ||
            (value >= 0xd800 && value <= 0xdfff))
            throw std::runtime_error("Invalid UTF-8 code point.");
    }
}
} // namespace

Source decode(std::string_view bytes, std::string name)
{
    if (bytes.size() > max_input_bytes)
        throw std::runtime_error("Input exceeds the supported 32 MiB file size.");
    Source source{std::move(name), {}, "UTF-8", bytes.size()};
    const auto byte = [&](std::size_t at) {
        return static_cast<unsigned char>(bytes[at]);
    };
    if (bytes.size() >= 2 &&
        ((byte(0) == 0xff && byte(1) == 0xfe) ||
         (byte(0) == 0xfe && byte(1) == 0xff))) {
        const bool little = byte(0) == 0xff;
        source.encoding = little ? "UTF-16 LE (BOM)" : "UTF-16 BE (BOM)";
        if (bytes.size() % 2 != 0)
            throw std::runtime_error("UTF-16 input has an incomplete code unit.");
        const auto unit = [&](std::size_t at) -> std::uint32_t {
            return little ? byte(at) | (byte(at + 1) << 8)
                          : (byte(at) << 8) | byte(at + 1);
        };
        source.text.reserve(bytes.size());
        for (std::size_t i = 2; i < bytes.size(); i += 2) {
            auto value = unit(i);
            if (value >= 0xd800 && value <= 0xdbff) {
                if (i + 3 >= bytes.size())
                    throw std::runtime_error("Truncated UTF-16 surrogate pair.");
                const auto low = unit(i + 2);
                if (low < 0xdc00 || low > 0xdfff)
                    throw std::runtime_error("Invalid UTF-16 surrogate pair.");
                value = 0x10000 + ((value - 0xd800) << 10) + low - 0xdc00;
                i += 2;
            }
            append_utf8(source.text, value);
        }
    } else {
        if (bytes.starts_with("\xef\xbb\xbf")) {
            bytes.remove_prefix(3);
            source.encoding = "UTF-8 (BOM)";
        }
        validate_utf8(bytes);
        source.text = bytes;
    }
    return source;
}

std::string number(double value, int decimals)
{
    if (!std::isfinite(value))
        throw std::runtime_error("Cannot write a non-finite number.");
    if (value == 0) value = 0; // Avoid displaying negative zero.
    char buffer[512];
    const auto converted = std::to_chars(buffer, buffer + sizeof(buffer),
        value, std::chars_format::fixed, decimals);
    if (converted.ec != std::errc{})
        throw std::runtime_error("Number cannot be serialized.");
    return {buffer, converted.ptr};
}
} // namespace lean
