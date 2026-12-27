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

#include "core/version.hpp"
#include "ui/dialogs/AboutDialog.hpp"
#include "ui/main_window.hpp"

#include <QAction>
#include <QApplication>
#include <QDesktopServices>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <QtTest>

class UrlOpenSpy : public QObject
{
    Q_OBJECT

public:
    QUrl last_url;
    int open_count = 0;

public slots:
    void handle(const QUrl &url)
    {
        last_url = url;
        ++open_count;
    }
};

class TestHelpAbout : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void aboutDialogRichTextAndLinks();
    void aboutDialogBodyFitsHeightForWidth();
    void helpMenuActionsExistAndAreWired();
    void userGuideActionOpensGuideUrlWithoutBrowser();
};

namespace {

QAction *helpAction(nanovna::MainWindow &window, const QString &object_name)
{
    return window.findChild<QAction *>(object_name);
}

QMenu *helpMenu(nanovna::MainWindow &window)
{
    if (window.menuBar() == nullptr) {
        return nullptr;
    }
    for (QAction *action : window.menuBar()->actions()) {
        if (action->menu() != nullptr && action->text().contains(QStringLiteral("Help"))) {
            return action->menu();
        }
    }
    return nullptr;
}

}  // namespace

void TestHelpAbout::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication::setOrganizationName(QStringLiteral("nanovna-saver-cpp-tests"));
    QApplication::setApplicationName(QStringLiteral("test_help_about"));
    QSettings settings;
    settings.clear();
}

void TestHelpAbout::aboutDialogRichTextAndLinks()
{
    nanovna::AboutDialog dialog;
    QCOMPARE(dialog.objectName(), QStringLiteral("aboutDialog"));
    QCOMPARE(dialog.windowTitle(), QStringLiteral("About NanoVNA-Saver C++"));

    auto *title = dialog.findChild<QLabel *>(QStringLiteral("aboutTitle"));
    QVERIFY(title != nullptr);
    QCOMPARE(title->textFormat(), Qt::RichText);
    QVERIFY(title->text().contains(QStringLiteral("NanoVNA Saver (C++20 / Qt 6.12)")));

    auto *body = dialog.findChild<QLabel *>(QStringLiteral("aboutBody"));
    QVERIFY(body != nullptr);
    QCOMPARE(body->textFormat(), Qt::RichText);
    QVERIFY(body->openExternalLinks());
    QVERIFY(body->textInteractionFlags().testFlag(Qt::LinksAccessibleByMouse));

    const QString html = dialog.aboutHtml();
    QVERIFY(html.contains(QStringLiteral("Numeric Solutions")));
    QVERIFY(html.contains(nanovna::coreVersion()));
    QVERIFY(html.contains(QStringLiteral("GPL-3.0-or-later")));
    QVERIFY(html.contains(QStringLiteral("NanoVNA-Saver/nanovna-saver")));
    QVERIFY(html.contains(QStringLiteral("Qt Canvas Painter")));
    QVERIFY(html.contains(QStringLiteral("LiteVNA 64 / LiteVNA 67")));
    QVERIFY(html.contains(QStringLiteral("S-A-A-2")));
    QVERIFY(html.contains(QStringLiteral("VNA6000")));
    QVERIFY(html.contains(QStringLiteral("Model dropdown")));
    QVERIFY(html.contains(QStringLiteral("Auto-detect")));
    QVERIFY(html.contains(QStringLiteral("Right Y-axis")));
    QVERIFY(html.contains(QStringLiteral("JMP-style 3-zone")));
    QVERIFY(html.contains(QStringLiteral(".itx")));
    QVERIFY(html.contains(QStringLiteral(".h5xp")));
    QVERIFY(html.contains(nanovna::AboutDialog::repositoryUrl().toString()));
    QVERIFY(html.contains(nanovna::AboutDialog::userGuideUrl().toString()));
    QCOMPARE(nanovna::AboutDialog::repositoryUrl(),
             QUrl(QStringLiteral("https://github.com/Numeric-Solutions/nanovna-saver-cpp")));
    QCOMPARE(nanovna::AboutDialog::userGuideUrl(),
             QUrl(QStringLiteral(
                 "https://github.com/Numeric-Solutions/nanovna-saver-cpp/blob/main/docs/USER_GUIDE.md")));
}

void TestHelpAbout::aboutDialogBodyFitsHeightForWidth()
{
    nanovna::AboutDialog dialog;
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    QCoreApplication::processEvents();

    QLabel *body = dialog.bodyLabel();
    QVERIFY(body != nullptr);
    QVERIFY(body->width() > 0);
    const int needed = body->heightForWidth(body->width());
    QVERIFY2(needed > 0, "About body heightForWidth should be positive");
    QVERIFY2(body->height() >= needed,
             qPrintable(QStringLiteral("About body height %1 is less than heightForWidth %2")
                            .arg(body->height())
                            .arg(needed)));
    QVERIFY(dialog.aboutHtml().contains(QStringLiteral("GitHub repository")));
    QVERIFY(dialog.aboutHtml().contains(QStringLiteral("User Guide")));
}

void TestHelpAbout::helpMenuActionsExistAndAreWired()
{
    nanovna::MainWindow window;
    QMenu *menu = helpMenu(window);
    QVERIFY(menu != nullptr);

    QAction *guide = helpAction(window, QStringLiteral("helpUserGuide"));
    QAction *about = helpAction(window, QStringLiteral("helpAbout"));
    QVERIFY(guide != nullptr);
    QVERIFY(about != nullptr);
    QCOMPARE(guide->text(), QStringLiteral("User Guide"));
    QCOMPARE(about->text(), QStringLiteral("About"));
    QVERIFY(menu->actions().contains(guide));
    QVERIFY(menu->actions().contains(about));
    QVERIFY(!guide->toolTip().trimmed().isEmpty());
    QVERIFY(!about->toolTip().trimmed().isEmpty());

    about->trigger();
    auto *dialog = window.findChild<nanovna::AboutDialog *>(QStringLiteral("aboutDialog"));
    QVERIFY(dialog != nullptr);
    QVERIFY(dialog->isVisible());
    QVERIFY(dialog->aboutHtml().contains(nanovna::AboutDialog::userGuideUrl().toString()));
    QLabel *body = dialog->bodyLabel();
    QVERIFY(body != nullptr);
    QVERIFY(body->height() >= body->heightForWidth(body->width()));
    dialog->hide();
}

void TestHelpAbout::userGuideActionOpensGuideUrlWithoutBrowser()
{
    UrlOpenSpy spy;
    QDesktopServices::setUrlHandler(QStringLiteral("https"), &spy, "handle");

    nanovna::MainWindow window;
    QAction *guide = helpAction(window, QStringLiteral("helpUserGuide"));
    QVERIFY(guide != nullptr);
    guide->trigger();

    QCOMPARE(spy.open_count, 1);
    QCOMPARE(spy.last_url, nanovna::AboutDialog::userGuideUrl());

    QDesktopServices::unsetUrlHandler(QStringLiteral("https"));
}

QTEST_MAIN(TestHelpAbout)
#include "test_help_about.moc"
