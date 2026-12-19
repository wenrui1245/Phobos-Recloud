// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <system_error>

namespace PhobosRules::Text {

namespace detail {

[[nodiscard]] constexpr bool IsSpace(const char c) noexcept
{
    return c == ' ' || c == '\t' || c == '\n'
        || c == '\r' || c == '\f' || c == '\v';
}

[[nodiscard]] constexpr char AsciiLower(const char c) noexcept
{
    return c >= 'A' && c <= 'Z'
        ? static_cast<char>(c + ('a' - 'A'))
        : c;
}

[[nodiscard]] constexpr bool EqualIgnoreCase(
    const std::string_view text,
    const std::string_view expected) noexcept
{
    if (text.size() != expected.size()) {
        return false;
    }

    for (std::size_t i = 0; i < text.size(); ++i) {
        if (AsciiLower(text[i]) != expected[i]) {
            return false;
        }
    }

    return true;
}

[[nodiscard]] constexpr bool IsDigit(const char c) noexcept
{
    return c >= '0' && c <= '9';
}

} // namespace detail

// Whitespace is the six ASCII whitespace characters, independent of locale.
[[nodiscard]] constexpr std::string_view trim(
    std::string_view text) noexcept
{
    while (!text.empty() && detail::IsSpace(text.front())) {
        text.remove_prefix(1);
    }

    while (!text.empty() && detail::IsSpace(text.back())) {
        text.remove_suffix(1);
    }

    return text;
}

[[nodiscard]] inline bool ParseBool(
    std::string_view text,
    std::int32_t& out) noexcept
{
    text = trim(text);

    if (text == "1"
        || detail::EqualIgnoreCase(text, "yes")
        || detail::EqualIgnoreCase(text, "true")
        || detail::EqualIgnoreCase(text, "on")) {
        out = 1;
        return true;
    }

    if (text == "0"
        || detail::EqualIgnoreCase(text, "no")
        || detail::EqualIgnoreCase(text, "false")
        || detail::EqualIgnoreCase(text, "off")) {
        out = 0;
        return true;
    }

    return false;
}

[[nodiscard]] inline bool ParseInt(
    std::string_view text,
    std::int32_t& out) noexcept
{
    text = trim(text);
    if (text.empty()) {
        return false;
    }

    // Integer from_chars accepts '-', but not a leading '+'.
    if (text.front() == '+') {
        text.remove_prefix(1);
        if (text.empty() || !detail::IsDigit(text.front())) {
            return false;
        }
    }

    std::int32_t value = 0;
    const char* const end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value, 10);

    if (result.ec != std::errc{} || result.ptr != end) {
        return false;
    }

    out = value;
    return true;
}

// A trailing '%' divides the parsed value by 100; internal whitespace is invalid.
// Both the numeric literal and the scaled result must fit in double.
[[nodiscard]] inline bool ParseReal(
    std::string_view text,
    double& out) noexcept
{
    text = trim(text);
    if (text.empty()) {
        return false;
    }

    const bool percentage = text.back() == '%';
    if (percentage) {
        text.remove_suffix(1);
        if (text.empty()) {
            return false;
        }
    }

    // Floating-point from_chars accepts '-', but not a leading '+'.
    if (text.front() == '+') {
        text.remove_prefix(1);
        if (text.empty()
            || (!detail::IsDigit(text.front()) && text.front() != '.')) {
            return false;
        }
    }

    double value = 0.0;
    const char* const end = text.data() + text.size();
    const auto result = std::from_chars(
        text.data(), end, value, std::chars_format::general);

    if (result.ec != std::errc{}
        || result.ptr != end
        || !std::isfinite(value)) {
        return false;
    }

    if (percentage) {
        const double scaled = value / 100.0;
        if (!std::isfinite(scaled) || (value != 0.0 && scaled == 0.0)) {
            return false;
        }
        value = scaled;
    }

    out = value;
    return true;
}

[[nodiscard]] inline bool ParseRGB(
    std::string_view text,
    std::int32_t (&out)[3]) noexcept
{
    text = trim(text);

    const std::size_t firstComma = text.find(',');
    if (firstComma == std::string_view::npos) {
        return false;
    }

    const std::size_t secondComma = text.find(',', firstComma + 1);
    if (secondComma == std::string_view::npos) {
        return false;
    }

    std::int32_t values[3] = {};

    if (!ParseInt(text.substr(0, firstComma), values[0])
        || !ParseInt(
            text.substr(firstComma + 1, secondComma - firstComma - 1),
            values[1])
        || !ParseInt(text.substr(secondComma + 1), values[2])) {
        return false;
    }

    if (values[0] < 0 || values[0] > 255
        || values[1] < 0 || values[1] > 255
        || values[2] < 0 || values[2] > 255) {
        return false;
    }

    out[0] = values[0];
    out[1] = values[1];
    out[2] = values[2];
    return true;
}

// Copies trimmed text and a terminating NUL; overlapping input is supported.
template <std::size_t N>
[[nodiscard]] inline bool ParseName(
    std::string_view text,
    char (&out)[N]) noexcept
{
    static_assert(N > 0, "The destination must have room for a terminating NUL.");

    text = trim(text);
    if (text.empty()
        || text.size() >= N
        || text.find('\0') != std::string_view::npos) {
        return false;
    }

    const std::size_t length = text.size();
    std::memmove(out, text.data(), length);
    out[length] = '\0';
    return true;
}

// Copies the trimmed whole list, preserving whitespace around individual items.
// Commas are separators only; quoting and escaping are not interpreted.
template <std::size_t N>
[[nodiscard]] inline bool ParseList(
    std::string_view text,
    char (&out)[N]) noexcept
{
    static_assert(N > 0, "The destination must have room for a terminating NUL.");

    text = trim(text);
    if (text.empty() || text.size() >= N) {
        return false;
    }

    std::size_t begin = 0;

    for (;;) {
        const std::size_t comma = text.find(',', begin);
        const std::size_t end =
            comma == std::string_view::npos ? text.size() : comma;

        if (trim(text.substr(begin, end - begin)).empty()) {
            return false;
        }

        if (comma == std::string_view::npos) {
            break;
        }

        begin = comma + 1;
    }

    return ParseName(text, out);
}

} // namespace PhobosRules::Text
