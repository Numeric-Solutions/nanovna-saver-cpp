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

#pragma once

#include "core/RFTools.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QString>
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <limits>

inline QString goldenDir()
{
    return QString::fromUtf8(NANOVNA_GOLDEN_DIR);
}

inline QString testDataDir()
{
    return QString::fromUtf8(NANOVNA_TEST_DATA_DIR);
}

inline QJsonObject loadGolden(const QString &fileName)
{
    const QString path = QDir(goldenDir()).filePath(fileName);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        QTest::qFail(qPrintable(QStringLiteral("failed to open %1: %2")
                                    .arg(path, file.errorString())),
                     __FILE__,
                     __LINE__);
        return {};
    }
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError) {
        QTest::qFail(qPrintable(QStringLiteral("JSON parse failed for %1: %2")
                                    .arg(path, error.errorString())),
                     __FILE__,
                     __LINE__);
        return {};
    }
    return doc.object();
}

inline double jsonNumber(const QJsonValue &value)
{
    if (value.isString()) {
        const QString text = value.toString();
        if (text == QLatin1String("Infinity")) {
            return std::numeric_limits<double>::infinity();
        }
        if (text == QLatin1String("-Infinity")) {
            return -std::numeric_limits<double>::infinity();
        }
        if (text == QLatin1String("NaN")) {
            return std::numeric_limits<double>::quiet_NaN();
        }
    }
    return value.toDouble();
}

inline nanovna::Complex jsonComplex(const QJsonValue &value)
{
    if (value.isString()) {
        return {jsonNumber(value), 0.0};
    }
    const QJsonObject obj = value.toObject();
    return {jsonNumber(obj.value(QStringLiteral("re"))),
            jsonNumber(obj.value(QStringLiteral("im")))};
}

inline nanovna::Datapoint jsonDatapoint(const QJsonObject &obj)
{
    return {static_cast<std::int64_t>(jsonNumber(obj.value(QStringLiteral("freq_hz")))),
            jsonNumber(obj.value(QStringLiteral("re"))),
            jsonNumber(obj.value(QStringLiteral("im")))};
}

inline bool nearlyEqual(double actual, double expected, double abs_tol, double rel_tol)
{
    if (std::isnan(actual) && std::isnan(expected)) {
        return true;
    }
    if (std::isinf(actual) || std::isinf(expected)) {
        return actual == expected
            || (std::isinf(actual) && std::isinf(expected)
                && std::signbit(actual) == std::signbit(expected));
    }
    const double diff = std::abs(actual - expected);
    return diff <= abs_tol
        || diff <= rel_tol * std::max(std::abs(actual), std::abs(expected));
}

inline void compareNumber(double actual, double expected, double abs_tol = 1e-12,
                          double rel_tol = 1e-12)
{
    QVERIFY2(nearlyEqual(actual, expected, abs_tol, rel_tol),
             qPrintable(QStringLiteral("actual=%1 expected=%2")
                            .arg(actual, 0, 'g', 17)
                            .arg(expected, 0, 'g', 17)));
}

inline void compareComplex(nanovna::Complex actual, nanovna::Complex expected,
                           double abs_tol = 1e-12, double rel_tol = 1e-12)
{
    compareNumber(actual.real(), expected.real(), abs_tol, rel_tol);
    compareNumber(actual.imag(), expected.imag(), abs_tol, rel_tol);
}
