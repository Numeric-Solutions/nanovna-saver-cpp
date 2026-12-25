// NanoVNASaver
//
// Qt 6 / C++ port of NanoVNA-Saver
// Copyright (C) 2019, 2020 Rune B. Broberg
// Copyright (C) 2020ff NanoVNA-Saver Authors
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.

#include "hardware/ProtocolParse.h"

#include <QRegularExpression>

#include <charconv>
#include <cmath>
#include <string>
#include <system_error>

namespace nanovna {
namespace {

std::string_view trimView(std::string_view text)
{
    while (!text.empty()
           && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r'
               || text.front() == '\n')) {
        text.remove_prefix(1);
    }
    while (!text.empty()
           && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r'
               || text.back() == '\n')) {
        text.remove_suffix(1);
    }
    return text;
}

}  // namespace

std::optional<std::int64_t> parseInt64(std::string_view text)
{
    text = trimView(text);
    if (text.empty()) {
        return std::nullopt;
    }
    std::int64_t value = 0;
    const char *begin = text.data();
    const char *end = begin + text.size();
    const auto result = std::from_chars(begin, end, value);
    if (result.ec != std::errc{} || result.ptr != end) {
        return std::nullopt;
    }
    return value;
}

std::optional<double> parseDouble(std::string_view text)
{
    text = trimView(text);
    if (text.empty()) {
        return std::nullopt;
    }
    double value = 0.0;
    const char *begin = text.data();
    const char *end = begin + text.size();
    const auto result = std::from_chars(begin, end, value);
    if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(value)) {
        return std::nullopt;
    }
    return value;
}

std::optional<Complex> parseComplexPair(std::string_view text)
{
    text = trimView(text);
    const auto split = text.find_first_of(" \t");
    if (split == std::string_view::npos) {
        return std::nullopt;
    }
    const auto re = parseDouble(text.substr(0, split));
    const auto im = parseDouble(text.substr(split + 1));
    if (!re || !im) {
        return std::nullopt;
    }
    return Complex{*re, *im};
}

std::optional<std::int64_t> parseFrequencyLine(std::string_view text)
{
    text = trimView(text);
    if (const auto as_int = parseInt64(text)) {
        return as_int;
    }
    if (const auto pair = parseComplexPair(text)) {
        return static_cast<std::int64_t>(std::llround(pair->real()));
    }
    if (const auto as_double = parseDouble(text)) {
        return static_cast<std::int64_t>(std::llround(*as_double));
    }
    return std::nullopt;
}

QByteArray formatInt64(std::int64_t value)
{
    char buf[32];
    const auto result = std::to_chars(buf, buf + sizeof(buf), value);
    if (result.ec != std::errc{}) {
        return QByteArray::number(value);
    }
    return QByteArray(buf, static_cast<int>(result.ptr - buf));
}

QString trimAscii(const QByteArray &line)
{
    return QString::fromLatin1(line).trimmed();
}

FirmwareVersion FirmwareVersion::parse(const QString &text)
{
    static const QRegularExpression rx(
        QStringLiteral(R"(\D*(\d+)\.(\d+)\.?(\d+)?(.*))"));
    const QRegularExpressionMatch match = rx.match(text);
    if (!match.hasMatch()) {
        return {};
    }
    FirmwareVersion version;
    version.major = match.captured(1).toInt();
    version.minor = match.captured(2).toInt();
    version.revision = match.captured(3).isEmpty() ? 0 : match.captured(3).toInt();
    version.note = match.captured(4);
    return version;
}

FirmwareVersion FirmwareVersion::build(int major, int minor, int revision, QString note)
{
    return FirmwareVersion{major, minor, revision, std::move(note)};
}

QString FirmwareVersion::toString() const
{
    return QString::number(major) + QLatin1Char('.') + QString::number(minor) + QLatin1Char('.')
        + QString::number(revision) + note;
}

}  // namespace nanovna
