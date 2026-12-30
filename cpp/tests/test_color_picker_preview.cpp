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

#include "session/SessionSettings.hpp"
#include "session/VnaController.hpp"
#include "ui/charts/ChartTheme.hpp"
#include "ui/charts/ChartTypes.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/TraceStyle.hpp"
#include "ui/dialogs/GnomeColorPicker.hpp"
#include "ui/dialogs/MarkerStyleDialog.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"

#include <QAction>
#include <QApplication>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <QWidget>
#include <QtTest>

#include <utility>

class TestColorPickerPreview : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void splitSwatchKeepsOriginalAndRestoresOnLeftClick();
    void traceStyleDialogLivePreviewRevertsOnPickerCancel();
    void markerStyleDialogLivePreviewRevertsOnPickerCancel();
    void traceContextOtherLivePreviewCancelAndOk();
    void traceContextOtherCancelKeepsCustomMarkerOnlyColor();
    void replacingChartWhileOtherPickerOpenIsSafe();
};

namespace {

const QColor kAmber(0xff, 0xc1, 0x07);

QAction *actionNamed(QMenu *menu, const QString &title)
{
    if (menu == nullptr) {
        return nullptr;
    }
    for (QAction *action : menu->actions()) {
        if (action->text() == title) {
            return action;
        }
    }
    return nullptr;
}

QMenu *submenuNamed(QMenu *menu, const QString &title)
{
    QAction *action = actionNamed(menu, title);
    return action == nullptr ? nullptr : action->menu();
}

nanovna::GnomeColorPickerDialog *activePicker()
{
    return qobject_cast<nanovna::GnomeColorPickerDialog *>(QApplication::activeModalWidget());
}

void closeLeftoverModals()
{
    if (QWidget *modal = QApplication::activeModalWidget()) {
        modal->close();
    }
}

class PickerWatch
{
public:
    bool ran = false;
    QString error;

    PickerWatch()
    {
        watchdog_.setSingleShot(false);
        QObject::connect(&watchdog_, &QTimer::timeout, &watchdog_, [this]() {
            if (error.isEmpty()) {
                error = QStringLiteral("color picker watchdog fired");
            }
            closeLeftoverModals();
        });
    }

    ~PickerWatch() { stop(); }

    PickerWatch(const PickerWatch &) = delete;
    PickerWatch &operator=(const PickerWatch &) = delete;

    template <typename Body>
    void start(Body &&body)
    {
        ran = false;
        error.clear();
        action_.stop();
        QObject::disconnect(&action_, nullptr, nullptr, nullptr);
        action_.setSingleShot(true);
        QObject::connect(&action_, &QTimer::timeout, &action_,
                         [this, body = std::forward<Body>(body)]() mutable {
                             ran = true;
                             body();
                             if (activePicker() != nullptr) {
                                 if (error.isEmpty()) {
                                     error = QStringLiteral("picker still open after callback");
                                 }
                                 closeLeftoverModals();
                             }
                         });
        action_.start(0);
        watchdog_.start(2500);
    }

    void stop()
    {
        action_.stop();
        watchdog_.stop();
    }

private:
    QTimer action_;
    QTimer watchdog_;
};

QToolButton *amberSwatch(nanovna::GnomeColorPickerDialog *picker)
{
    if (picker == nullptr) {
        return nullptr;
    }
    return picker->findChild<QToolButton *>(QStringLiteral("gnomeSwatch_3_3"));
}

QPushButton *pickerCancel(nanovna::GnomeColorPickerDialog *picker)
{
    if (picker == nullptr) {
        return nullptr;
    }
    return picker->findChild<QPushButton *>(QStringLiteral("gnomeColorPickerCancel"));
}

QPushButton *pickerOk(nanovna::GnomeColorPickerDialog *picker)
{
    if (picker == nullptr) {
        return nullptr;
    }
    return picker->findChild<QPushButton *>(QStringLiteral("gnomeColorPickerOk"));
}

}  // namespace

void TestColorPickerPreview::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication::setOrganizationName(QStringLiteral("nanovna-saver-cpp-tests"));
    QApplication::setApplicationName(QStringLiteral("test_color_picker_preview"));
    QSettings settings;
    settings.clear();
}

void TestColorPickerPreview::splitSwatchKeepsOriginalAndRestoresOnLeftClick()
{
    QSettings settings;
    settings.clear();

    const QColor initial(0xff, 0xca, 0x28);
    nanovna::GnomeColorPickerDialog picker(initial);
    picker.show();
    QApplication::processEvents();

    QCOMPARE(picker.originalColor().rgb(), initial.rgb());
    QCOMPARE(picker.selectedColor().rgb(), initial.rgb());
    auto *original_label = picker.findChild<QLabel *>(QStringLiteral("gnomeOriginalLabel"));
    auto *new_label = picker.findChild<QLabel *>(QStringLiteral("gnomeNewLabel"));
    auto *original_hex = picker.findChild<QLabel *>(QStringLiteral("gnomeOriginalHex"));
    auto *new_hex = picker.findChild<QLabel *>(QStringLiteral("gnomeNewHex"));
    auto *compare = picker.compareSwatch();
    QVERIFY(original_label != nullptr);
    QVERIFY(new_label != nullptr);
    QVERIFY(original_hex != nullptr);
    QVERIFY(new_hex != nullptr);
    QVERIFY(compare != nullptr);
    QCOMPARE(original_label->text(), QStringLiteral("Original"));
    QCOMPARE(new_label->text(), QStringLiteral("New"));
    QCOMPARE(original_hex->text(), QStringLiteral("#ffca28"));
    QCOMPARE(new_hex->text(), QStringLiteral("#ffca28"));
    QCOMPARE(compare->width(), 56);
    QCOMPARE(compare->height(), 28);

    QSignalSpy preview(&picker, &nanovna::GnomeColorPickerDialog::colorPreviewChanged);
    QVERIFY(preview.isValid());

    QToolButton *amber = amberSwatch(&picker);
    QVERIFY(amber != nullptr);
    amber->click();
    QApplication::processEvents();
    QCOMPARE(picker.originalColor().rgb(), initial.rgb());
    QCOMPARE(picker.selectedColor(), kAmber);
    QCOMPARE(original_hex->text(), QStringLiteral("#ffca28"));
    QCOMPARE(new_hex->text(), QStringLiteral("#ffc107"));
    QVERIFY(picker.paletteGrid()->swatchSelected(3, 3));
    QCOMPARE(preview.count(), 1);
    QCOMPARE(preview.takeFirst().at(0).value<QColor>(), kAmber);

    const QImage image = compare->grab().toImage();
    QVERIFY(image.width() >= 56);
    QCOMPARE(image.pixelColor(8, 14), initial);
    QCOMPARE(image.pixelColor(image.width() - 9, 14), kAmber);
    QCOMPARE(image.pixelColor(image.width() / 2 - 1, 14), initial);
    QCOMPARE(image.pixelColor(image.width() / 2, 14), kAmber);

    QTest::mouseClick(compare, Qt::LeftButton, Qt::NoModifier,
                      QPoint(compare->width() / 4, compare->height() / 2));
    QApplication::processEvents();
    QCOMPARE(picker.originalColor().rgb(), initial.rgb());
    QCOMPARE(picker.selectedColor().rgb(), initial.rgb());
    QCOMPARE(new_hex->text(), QStringLiteral("#ffca28"));
    QVERIFY(!picker.paletteGrid()->swatchSelected(3, 3));
    QCOMPARE(preview.count(), 1);
    QCOMPARE(preview.takeFirst().at(0).value<QColor>().rgb(), initial.rgb());
}

void TestColorPickerPreview::traceStyleDialogLivePreviewRevertsOnPickerCancel()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    const QColor committed = window.currentTraceStyles().primary.lineColor;
    nanovna::TraceStyleDialog *dialog = window.traceStyleDialog();
    QVERIFY(dialog != nullptr);
    dialog->selectSlot(nanovna::TraceStyleSlot::Primary);
    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    auto *line = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("traceLineColor"));
    QVERIFY(width != nullptr);
    QVERIFY(line != nullptr);

    const double committed_width = window.currentTraceStyles().primary.lineWidth;
    width->setValue(committed_width + 1.0);
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, committed_width + 1.0);
    const nanovna::TraceStyleSet cancel_snapshot = dialog->originalStyles();
    QCOMPARE(cancel_snapshot.primary.lineColor.rgb(), committed.rgb());

    bool previewed = false;
    bool reverted = false;
    PickerWatch watch;
    watch.start([&]() {
        nanovna::GnomeColorPickerDialog *picker = activePicker();
        QToolButton *amber = amberSwatch(picker);
        QPushButton *cancel = pickerCancel(picker);
        if (picker == nullptr || amber == nullptr || cancel == nullptr) {
            watch.error = QStringLiteral("trace style color picker did not open");
            closeLeftoverModals();
            return;
        }
        amber->click();
        QApplication::processEvents();
        previewed = window.currentTraceStyles().primary.lineColor.rgb() == kAmber.rgb()
            && line->color().rgb() == kAmber.rgb()
            && nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.lineColor.rgb()
                == committed.rgb()
            && dialog->originalStyles().primary.lineColor.rgb() == committed.rgb()
            && dialog->originalStyles().primary.lineWidth == cancel_snapshot.primary.lineWidth;
        cancel->click();
    });
    line->click();
    watch.stop();
    QApplication::processEvents();
    QVERIFY2(watch.ran, "trace style color picker callback never ran");
    QVERIFY2(watch.error.isEmpty(), qPrintable(watch.error));
    QVERIFY(previewed);
    reverted = window.currentTraceStyles().primary.lineColor.rgb() == committed.rgb()
        && line->color().rgb() == committed.rgb()
        && window.currentTraceStyles().primary.lineWidth == committed_width + 1.0
        && dialog->originalStyles().primary.lineColor.rgb() == committed.rgb()
        && nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.lineColor.rgb()
            == committed.rgb();
    QVERIFY(reverted);
    QCOMPARE(dialog->originalStyles().primary.lineWidth, cancel_snapshot.primary.lineWidth);

    auto *dialog_cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    QVERIFY(dialog_cancel != nullptr);
    dialog_cancel->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineColor.rgb(), committed.rgb());
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, committed_width);
}

void TestColorPickerPreview::markerStyleDialogLivePreviewRevertsOnPickerCancel()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    const auto initial_marker = controller->markers().marker(1);
    QVERIFY(initial_marker.has_value());
    const QColor committed = initial_marker->color;

    nanovna::MarkerStyleDialog *dialog = window.markerStyleDialog();
    QVERIFY(dialog != nullptr);
    auto *color = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("markerStyleColor"));
    QVERIFY(color != nullptr);
    const auto original_markers = dialog->originalMarkers();

    bool previewed = false;
    bool reverted = false;
    PickerWatch watch;
    watch.start([&]() {
        nanovna::GnomeColorPickerDialog *picker = activePicker();
        QToolButton *amber = amberSwatch(picker);
        QPushButton *cancel = pickerCancel(picker);
        if (picker == nullptr || amber == nullptr || cancel == nullptr) {
            watch.error = QStringLiteral("marker style color picker did not open");
            closeLeftoverModals();
            return;
        }
        amber->click();
        QApplication::processEvents();
        const auto preview_marker = controller->markers().marker(1);
        const QString preview_stored = settings.value(QStringLiteral("marker/0/color")).toString();
        previewed = preview_marker.has_value() && preview_marker->color.rgb() == kAmber.rgb()
            && color->color().rgb() == kAmber.rgb()
            && (preview_stored.isEmpty()
                || nanovna::colorFromHex(preview_stored, committed).rgb() == committed.rgb());
        cancel->click();
    });
    color->click();
    watch.stop();
    QApplication::processEvents();
    QVERIFY2(watch.ran, "marker style color picker callback never ran");
    QVERIFY2(watch.error.isEmpty(), qPrintable(watch.error));
    QVERIFY(previewed);
    const auto reverted_marker = controller->markers().marker(1);
    const QString reverted_stored = settings.value(QStringLiteral("marker/0/color")).toString();
    reverted = reverted_marker.has_value() && reverted_marker->color.rgb() == committed.rgb()
        && color->color().rgb() == committed.rgb()
        && (reverted_stored.isEmpty()
            || nanovna::colorFromHex(reverted_stored, committed).rgb() == committed.rgb());
    QVERIFY(reverted);
    QCOMPARE(dialog->originalMarkers().front().color.rgb(), original_markers.front().color.rgb());

    auto *dialog_cancel = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleCancel"));
    QVERIFY(dialog_cancel != nullptr);
    dialog_cancel->click();
    QApplication::processEvents();
    const auto final_marker = controller->markers().marker(1);
    QVERIFY(final_marker.has_value());
    QCOMPARE(final_marker->color.rgb(), committed.rgb());
}

void TestColorPickerPreview::traceContextOtherLivePreviewCancelAndOk()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    const QColor committed = window.currentTraceStyles().primary.lineColor;
    nanovna::TraceStyleDialog *dialog = window.traceStyleDialog();
    QVERIFY(dialog != nullptr);
    dialog->selectSlot(nanovna::TraceStyleSlot::Primary);
    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    QVERIFY(width != nullptr);
    const double committed_width = window.currentTraceStyles().primary.lineWidth;
    width->setValue(committed_width + 1.0);
    QApplication::processEvents();
    const nanovna::TraceStyleSet cancel_snapshot = dialog->originalStyles();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);

    bool previewed = false;
    bool reverted = false;
    PickerWatch cancel_watch;
    cancel_watch.start([&]() {
        nanovna::GnomeColorPickerDialog *picker = activePicker();
        QToolButton *amber = amberSwatch(picker);
        QPushButton *cancel = pickerCancel(picker);
        if (picker == nullptr || amber == nullptr || cancel == nullptr) {
            cancel_watch.error = QStringLiteral("trace context color picker did not open");
            closeLeftoverModals();
            return;
        }
        amber->click();
        QApplication::processEvents();
        previewed = window.currentTraceStyles().primary.lineColor.rgb() == kAmber.rgb()
            && chart->traceStyles().primary.lineColor.rgb() == kAmber.rgb()
            && nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.lineColor.rgb()
                == committed.rgb()
            && dialog->originalStyles().primary.lineColor.rgb()
                == cancel_snapshot.primary.lineColor.rgb()
            && dialog->originalStyles().primary.lineWidth == cancel_snapshot.primary.lineWidth;
        cancel->click();
    });
    QMenu menu;
    chart->fillTraceContextMenu(&menu, nanovna::TraceStyleSlot::Primary);
    QMenu *color_menu = submenuNamed(&menu, QStringLiteral("Color"));
    QVERIFY(color_menu != nullptr);
    QAction *other = actionNamed(color_menu, QStringLiteral("Other…"));
    QVERIFY(other != nullptr);
    other->trigger();
    cancel_watch.stop();
    QApplication::processEvents();
    QVERIFY2(cancel_watch.ran, "trace context cancel picker callback never ran");
    QVERIFY2(cancel_watch.error.isEmpty(), qPrintable(cancel_watch.error));
    QVERIFY(previewed);
    reverted = window.currentTraceStyles().primary.lineColor.rgb() == committed.rgb()
        && chart->traceStyles().primary.lineColor.rgb() == committed.rgb()
        && window.currentTraceStyles().primary.lineWidth == committed_width + 1.0
        && dialog->originalStyles().primary.lineColor.rgb()
            == cancel_snapshot.primary.lineColor.rgb()
        && nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.lineColor.rgb()
            == committed.rgb();
    QVERIFY(reverted);

    bool committed_ok = false;
    PickerWatch ok_watch;
    ok_watch.start([&]() {
        nanovna::GnomeColorPickerDialog *picker = activePicker();
        QToolButton *amber = amberSwatch(picker);
        QPushButton *ok = pickerOk(picker);
        if (picker == nullptr || amber == nullptr || ok == nullptr) {
            ok_watch.error = QStringLiteral("trace context commit picker did not open");
            closeLeftoverModals();
            return;
        }
        amber->click();
        QApplication::processEvents();
        ok->click();
    });
    QMenu commit_menu;
    chart->fillTraceContextMenu(&commit_menu, nanovna::TraceStyleSlot::Primary);
    QMenu *commit_color = submenuNamed(&commit_menu, QStringLiteral("Color"));
    QVERIFY(commit_color != nullptr);
    QAction *commit_other = actionNamed(commit_color, QStringLiteral("Other…"));
    QVERIFY(commit_other != nullptr);
    commit_other->trigger();
    ok_watch.stop();
    QApplication::processEvents();
    QVERIFY2(ok_watch.ran, "trace context commit picker callback never ran");
    QVERIFY2(ok_watch.error.isEmpty(), qPrintable(ok_watch.error));
    committed_ok = window.currentTraceStyles().primary.lineColor.rgb() == kAmber.rgb()
        && nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.lineColor.rgb()
            == kAmber.rgb();
    QVERIFY(committed_ok);

    auto *dialog_cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    QVERIFY(dialog_cancel != nullptr);
    dialog_cancel->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, committed_width);
}

void TestColorPickerPreview::traceContextOtherCancelKeepsCustomMarkerOnlyColor()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    const QColor custom_marker(0xe0, 0x1b, 0x24);
    nanovna::TraceStyleSet styles = window.currentTraceStyles();
    const QColor original_line = styles.primary.lineColor;
    styles.primary.connected = false;
    styles.primary.markerShape = nanovna::PointMarkerShape::Point;
    styles.primary.markerUsesLineColor = false;
    styles.primary.markerColor = custom_marker;
    window.setTraceStyles(styles);

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    QCOMPARE(chart->traceStyles().primary.resolvedMarkerColor().rgb(), custom_marker.rgb());

    bool started_at_marker = false;
    bool previewed = false;
    PickerWatch watch;
    watch.start([&]() {
        nanovna::GnomeColorPickerDialog *picker = activePicker();
        QToolButton *amber = amberSwatch(picker);
        QPushButton *cancel = pickerCancel(picker);
        if (picker == nullptr || amber == nullptr || cancel == nullptr) {
            watch.error = QStringLiteral("custom marker color picker did not open");
            closeLeftoverModals();
            return;
        }
        started_at_marker = picker->originalColor().rgb() == custom_marker.rgb()
            && picker->selectedColor().rgb() == custom_marker.rgb();
        amber->click();
        QApplication::processEvents();
        previewed = window.currentTraceStyles().primary.resolvedMarkerColor().rgb() == kAmber.rgb();
        cancel->click();
    });
    QMenu menu;
    chart->fillTraceContextMenu(&menu, nanovna::TraceStyleSlot::Primary);
    QMenu *color_menu = submenuNamed(&menu, QStringLiteral("Color"));
    QVERIFY(color_menu != nullptr);
    QAction *other = actionNamed(color_menu, QStringLiteral("Other…"));
    QVERIFY(other != nullptr);
    other->trigger();
    watch.stop();
    QApplication::processEvents();
    QVERIFY2(watch.ran, "custom marker color picker callback never ran");
    QVERIFY2(watch.error.isEmpty(), qPrintable(watch.error));
    QVERIFY(started_at_marker);
    QVERIFY(previewed);

    const nanovna::TraceStyle live = window.currentTraceStyles().primary;
    QCOMPARE(live.lineColor.rgb(), original_line.rgb());
    QCOMPARE(live.markerColor.rgb(), custom_marker.rgb());
    QVERIFY(!live.markerUsesLineColor);
    QCOMPARE(chart->traceStyles().primary.lineColor.rgb(), original_line.rgb());
    QCOMPARE(chart->traceStyles().primary.markerColor.rgb(), custom_marker.rgb());
    QVERIFY(!chart->traceStyles().primary.markerUsesLineColor);
    QCOMPARE(nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.markerColor.rgb(),
             custom_marker.rgb());
    QVERIFY(!nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark)
                 .primary.markerUsesLineColor);
}

void TestColorPickerPreview::replacingChartWhileOtherPickerOpenIsSafe()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    const nanovna::ChartKind original_kind = chart->chartKind();
    const nanovna::ChartKind replacement =
        original_kind == nanovna::ChartKind::Smith ? nanovna::ChartKind::LogMagS11
                                                   : nanovna::ChartKind::Smith;

    bool replaced = false;
    PickerWatch watch;
    watch.start([&]() {
        nanovna::GnomeColorPickerDialog *picker = activePicker();
        if (picker == nullptr) {
            watch.error = QStringLiteral("replacement color picker did not open");
            closeLeftoverModals();
            return;
        }
        window.setChartPaneKind(1, replacement);
        QApplication::processEvents();
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QApplication::processEvents();
        replaced = window.chartPane(1) != nullptr && window.chartPane(1)->chartKind() == replacement;
        if (nanovna::GnomeColorPickerDialog *open = activePicker()) {
            open->reject();
        }
    });
    QMenu menu;
    chart->fillTraceContextMenu(&menu, nanovna::TraceStyleSlot::Primary);
    QMenu *color_menu = submenuNamed(&menu, QStringLiteral("Color"));
    QVERIFY(color_menu != nullptr);
    QAction *other = actionNamed(color_menu, QStringLiteral("Other…"));
    QVERIFY(other != nullptr);
    other->trigger();
    watch.stop();
    QApplication::processEvents();
    QVERIFY2(watch.ran, "replacement color picker callback never ran");
    QVERIFY2(watch.error.isEmpty(), qPrintable(watch.error));
    QVERIFY(replaced);
    QVERIFY(window.chartPane(1) != nullptr);
}

QTEST_MAIN(TestColorPickerPreview)
#include "test_color_picker_preview.moc"
