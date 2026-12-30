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

// Per-process QSettings isolation for MainWindow tests.
//
// Call isolateProcessSettings() from initTestCase() before constructing any
// MainWindow. Each process gets its own application name (test name + PID) so
// two copies of the same test binary can run at once without sharing a
// settings file. Destroy every MainWindow before clearProcessSettings():
// ~MainWindow persists settings.

#include <QCoreApplication>
#include <QSettings>
#include <QStandardPaths>
#include <QString>

namespace nanovna::scenario {

inline void isolateProcessSettings(const QString &test_name)
{
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("nanovna-saver-cpp-tests"));
    QCoreApplication::setApplicationName(test_name + QLatin1Char('-')
                                         + QString::number(QCoreApplication::applicationPid()));
    QSettings settings;
    settings.clear();
    settings.sync();
}

inline void clearProcessSettings()
{
    QSettings settings;
    settings.clear();
    settings.sync();
}

}  // namespace nanovna::scenario
