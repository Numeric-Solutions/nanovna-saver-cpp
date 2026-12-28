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
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/FrequencyChart.hpp"
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/MarkerStyle.hpp"
#include "ui/charts/RealImagChart.hpp"
#include "ui/charts/SmithChart.hpp"
#include "ui/charts/TDRChart.hpp"
#include "ui/charts/TraceStyle.hpp"
#include "ui/dialogs/GnomeColorPicker.hpp"
#include "ui/dialogs/MarkerStyleDialog.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QIcon>
#include <QImage>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QtTest>

#include <cmath>

class TestMatchLineColor : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void markerStyleDialogMatchLineColorPreviewCancelAndOk();
    void matchedMarkerFollowsPrimaryAndTraceColorChanges();
    void matchedMarkerFollowsDragToImagOverlayAndSmithS21();
    void matchedMarkerFollowsThemeSwitch();
    void unusedReferenceOmittedUntilSweepLoaded();
    void openTraceStyleDialogRefreshesReferenceWithoutClobberingCancel();
    void dialogMatchedColorFallsBackWhenSecondaryMissingOrPrimaryHidden();
    void dialogListIconUpdatesAfterTraceDrag();
    void globalDialogMatchedColorFollowsReImDragAndHiddenPrimary();
    void matchedMarkerFollowsTertiaryRightY();
    void themeSwitchUpdatesOpenMarkerStyleDialog();
    void clearReferenceWhileReferenceRowSelected();
};

namespace {

std::vector<nanovna::Datapoint> sampleS11()
{
    std::vector<nanovna::Datapoint> data;
    for (int i = 0; i < 21; ++i) {
        const auto freq = 1000000LL * static_cast<std::int64_t>(i + 1);
        data.push_back({freq, 0.4 - 0.01 * static_cast<double>(i), 0.2});
    }
    return data;
}

std::vector<nanovna::Datapoint> sampleS21()
{
    std::vector<nanovna::Datapoint> data;
    for (int i = 0; i < 21; ++i) {
        const auto freq = 1000000LL * static_cast<std::int64_t>(i + 1);
        data.push_back({freq, 0.1, -0.3 + 0.01 * static_cast<double>(i)});
    }
    return data;
}

void prepareChart(nanovna::ChartWidget *chart)
{
    chart->resize(520, 340);
    chart->show();
    QApplication::processEvents();
    chart->update();
    QApplication::processEvents();
}

void drag(QWidget *widget, const QPoint &from, const QPoint &to)
{
    QTest::mouseMove(widget, from);
    QApplication::processEvents();
    QTest::mousePress(widget, Qt::LeftButton, Qt::NoModifier, from);
    QMouseEvent move(QEvent::MouseMove, QPointF(to), widget->mapToGlobal(to), Qt::NoButton, Qt::LeftButton,
                     Qt::NoModifier);
    QApplication::sendEvent(widget, &move);
    QTest::mouseRelease(widget, Qt::LeftButton, Qt::NoModifier, to);
    QApplication::processEvents();
}

QPoint markerPos(nanovna::ChartWidget *chart, int id)
{
    const nanovna::PixelPoint pixel = chart->frequencyMarkerPixel(id);
    return QPoint(static_cast<int>(std::lround(pixel.x)), static_cast<int>(std::lround(pixel.y)));
}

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

bool listContains(QListWidget *list, const QString &name)
{
    if (list == nullptr) {
        return false;
    }
    for (int i = 0; i < list->count(); ++i) {
        if (list->item(i) != nullptr && list->item(i)->text() == name) {
            return true;
        }
    }
    return false;
}

QColor listIconColor(QListWidget *list, int row)
{
    if (list == nullptr || row < 0 || row >= list->count() || list->item(row) == nullptr) {
        return {};
    }
    const QPixmap pixmap = list->item(row)->icon().pixmap(12, 12);
    if (pixmap.isNull()) {
        return {};
    }
    return pixmap.toImage().pixelColor(1, 1);
}

bool selectTraceNamed(nanovna::TraceStyleDialog *dialog, const QString &name)
{
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    if (list == nullptr) {
        return false;
    }
    for (int i = 0; i < list->count(); ++i) {
        if (list->item(i) != nullptr && list->item(i)->text() == name) {
            list->setCurrentRow(i);
            QApplication::processEvents();
            return true;
        }
    }
    return false;
}

bool entriesContainReference(const std::vector<nanovna::TraceStyleListEntry> &entries)
{
    for (const nanovna::TraceStyleListEntry &entry : entries) {
        if (entry.slot == nanovna::TraceStyleSlot::Reference) {
            return true;
        }
    }
    return false;
}

bool enableMatchLineColor(nanovna::MainWindow *window)
{
    nanovna::MarkerStyleDialog *dialog = window->markerStyleDialog();
    if (dialog == nullptr) {
        return false;
    }
    auto *match = dialog->findChild<QCheckBox *>(QStringLiteral("markerMatchLineColor"));
    auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleOk"));
    if (match == nullptr || ok == nullptr) {
        return false;
    }
    match->setChecked(true);
    QApplication::processEvents();
    ok->click();
    QApplication::processEvents();
    return true;
}

}  // namespace

void TestMatchLineColor::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication::setOrganizationName(QStringLiteral("nanovna-saver-cpp-tests"));
    QApplication::setApplicationName(QStringLiteral("test_match_line_color"));
    QSettings settings;
    settings.clear();
}

void TestMatchLineColor::init()
{
    QSettings settings;
    settings.clear();
}

void TestMatchLineColor::markerStyleDialogMatchLineColorPreviewCancelAndOk()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    nanovna::MarkerStyleDialog *dialog = window.markerStyleDialog();
    QVERIFY(dialog != nullptr);
    auto *match = dialog->findChild<QCheckBox *>(QStringLiteral("markerMatchLineColor"));
    auto *color = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("markerStyleColor"));
    QVERIFY(match != nullptr);
    QVERIFY(color != nullptr);
    QVERIFY(!match->isChecked());
    QVERIFY(color->isEnabled());
    QVERIFY(!controller->markers().marker(1)->match_line_color);

    const QColor custom(0x12, 0x34, 0x56);
    color->setColor(custom);
    emit color->colorChanged(custom);
    QApplication::processEvents();
    QCOMPARE(controller->markers().marker(1)->color, custom);

    match->setChecked(true);
    QApplication::processEvents();
    QVERIFY(!color->isEnabled());
    QVERIFY(controller->markers().marker(1)->match_line_color);
    QCOMPARE(color->color(), window.currentTraceStyles().primary.lineColor);
    QCOMPARE(window.chartPane(1)->resolvedFrequencyMarkerColor(1),
             window.currentTraceStyles().primary.lineColor);

    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QVERIFY(!controller->markers().marker(1)->match_line_color);
    QCOMPARE(controller->markers().marker(1)->color,
             nanovna::defaultFrequencyMarkerColor(nanovna::ChartThemeMode::Dark, 0));

    dialog = window.markerStyleDialog();
    match = dialog->findChild<QCheckBox *>(QStringLiteral("markerMatchLineColor"));
    color = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("markerStyleColor"));
    QVERIFY(match != nullptr);
    QVERIFY(color != nullptr);
    match->setChecked(true);
    QApplication::processEvents();
    auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleOk"));
    QVERIFY(ok != nullptr);
    ok->click();
    QApplication::processEvents();
    QVERIFY(controller->markers().marker(1)->match_line_color);
    QSettings settings;
    nanovna::MarkerModel loaded;
    loaded.addMarker(10000000, {}, QStringLiteral("M1"));
    loaded.addMarker(20000000, {}, QStringLiteral("M2"));
    nanovna::loadMarkerStyles(settings, loaded, nanovna::ChartThemeMode::Dark);
    QVERIFY(loaded.marker(1)->match_line_color);

    dialog = window.markerStyleDialog();
    match = dialog->findChild<QCheckBox *>(QStringLiteral("markerMatchLineColor"));
    color = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("markerStyleColor"));
    QVERIFY(match->isChecked());
    QVERIFY(!color->isEnabled());
    auto *reset = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleReset"));
    QVERIFY(reset != nullptr);
    reset->click();
    QApplication::processEvents();
    QVERIFY(!match->isChecked());
    QVERIFY(color->isEnabled());
    QVERIFY(!controller->markers().marker(1)->match_line_color);
    cancel = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QVERIFY(controller->markers().marker(1)->match_line_color);
}

void TestMatchLineColor::matchedMarkerFollowsPrimaryAndTraceColorChanges()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    const QColor original = chart->resolvedFrequencyMarkerColor(1);
    QCOMPARE(original, controller->markers().marker(1)->color);

    QVERIFY(enableMatchLineColor(&window));
    QCOMPARE(chart->resolvedFrequencyMarkerColor(1), window.currentTraceStyles().primary.lineColor);

    nanovna::TraceStyleSet styles = window.currentTraceStyles();
    styles.primary.lineColor = QColor(0xaa, 0x11, 0x22);
    styles.primary.markerColor = styles.primary.lineColor;
    window.setTraceStyles(styles);
    QApplication::processEvents();
    QCOMPARE(chart->resolvedFrequencyMarkerColor(1), QColor(0xaa, 0x11, 0x22));

    styles.primary.connected = false;
    styles.primary.lineStyle = nanovna::LineStyle::None;
    styles.primary.markerShape = nanovna::PointMarkerShape::Circle;
    styles.primary.markerUsesLineColor = false;
    styles.primary.markerColor = QColor(0x33, 0xcc, 0x77);
    window.setTraceStyles(styles);
    QApplication::processEvents();
    QCOMPARE(chart->resolvedFrequencyMarkerColor(1), QColor(0x33, 0xcc, 0x77));
}

void TestMatchLineColor::matchedMarkerFollowsDragToImagOverlayAndSmithS21()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    window.setChartPaneKind(1, nanovna::ChartKind::RealImagS11);
    QApplication::processEvents();
    QVERIFY(enableMatchLineColor(&window));

    nanovna::ChartWidget *reim = window.chartPane(1);
    QVERIFY(qobject_cast<nanovna::RealImagChart *>(reim) != nullptr);
    prepareChart(reim);
    QCOMPARE(reim->resolvedFrequencyMarkerColor(1), window.currentTraceStyles().primary.lineColor);

    const QPoint from = markerPos(reim, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Secondary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(reim);
    const QPoint imag = markerPos(reim, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Primary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(reim);
    drag(reim, from, QPoint(from.x(), imag.y()));
    QCOMPARE(controller->markers().marker(1)->trace_slot, nanovna::MarkerTraceSlot::Secondary);
    QCOMPARE(reim->resolvedFrequencyMarkerColor(1), window.currentTraceStyles().overlay.lineColor);

    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Primary);
    emit controller->markersChanged();
    QApplication::processEvents();
    window.setChartPaneKind(1, nanovna::ChartKind::LogMagS11);
    QApplication::processEvents();
    nanovna::ChartWidget *logmag = window.chartPane(1);
    QVERIFY(logmag != nullptr);
    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S11Phase;
    overlay.axis = nanovna::OverlayAxis::RightY;
    logmag->setOverlaySettings(overlay);
    QApplication::processEvents();
    prepareChart(logmag);
    const QPoint log_from = markerPos(logmag, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Secondary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(logmag);
    const QPoint overlay_pos = markerPos(logmag, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Primary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(logmag);
    drag(logmag, log_from, QPoint(log_from.x(), overlay_pos.y()));
    QCOMPARE(controller->markers().marker(1)->trace_slot, nanovna::MarkerTraceSlot::Secondary);
    QCOMPARE(logmag->resolvedFrequencyMarkerColor(1), window.currentTraceStyles().overlay.lineColor);

    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Primary);
    emit controller->markersChanged();
    QApplication::processEvents();
    nanovna::ChartWidget *smith = window.chartPane(0);
    auto *smith_chart = qobject_cast<nanovna::SmithChart *>(smith);
    QVERIFY(smith_chart != nullptr);
    smith_chart->setOverlayS21(true);
    QApplication::processEvents();
    prepareChart(smith);
    const QPoint smith_from = markerPos(smith, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Secondary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(smith);
    const QPoint s21 = markerPos(smith, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Primary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(smith);
    drag(smith, smith_from, s21);
    QCOMPARE(controller->markers().marker(1)->trace_slot, nanovna::MarkerTraceSlot::Secondary);
    QCOMPARE(smith->resolvedFrequencyMarkerColor(1), window.currentTraceStyles().overlay.lineColor);
}

void TestMatchLineColor::matchedMarkerFollowsThemeSwitch()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();
    QVERIFY(enableMatchLineColor(&window));

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    const QColor dark = chart->resolvedFrequencyMarkerColor(1);
    QCOMPARE(dark, nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Dark).lineColor);

    nanovna::DisplayLayout layout = window.currentDisplayLayout();
    layout.theme = nanovna::ChartThemeMode::Light;
    window.setDisplayLayout(layout);
    QApplication::processEvents();
    const QColor light = chart->resolvedFrequencyMarkerColor(1);
    QCOMPARE(light, nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Light).lineColor);
    QVERIFY(light != dark);
}

void TestMatchLineColor::unusedReferenceOmittedUntilSweepLoaded()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    nanovna::ChartWidget *logmag = window.chartPane(1);
    nanovna::ChartWidget *smith = window.chartPane(0);
    nanovna::ChartWidget *tdr = window.chartPane(3);
    QVERIFY(logmag != nullptr);
    QVERIFY(smith != nullptr);
    QVERIFY(qobject_cast<nanovna::TDRChart *>(tdr) != nullptr);
    QVERIFY(!entriesContainReference(logmag->traceStyleEntries()));
    QVERIFY(!entriesContainReference(smith->traceStyleEntries()));
    QVERIFY(!entriesContainReference(tdr->traceStyleEntries()));

    nanovna::TraceStyleDialog *dialog = window.traceStyleDialog();
    QVERIFY(dialog != nullptr);
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(list != nullptr);
    QVERIFY(!listContains(list, QStringLiteral("Reference Trace")));
    QCOMPARE(list->count(), 3);
    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();

    window.showTraceStyleDialogForChart(logmag);
    QApplication::processEvents();
    dialog = window.findChild<nanovna::TraceStyleDialog *>();
    list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(!listContains(list, QStringLiteral("Reference")));
    cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    cancel->click();
    QApplication::processEvents();

    nanovna::TraceStyleSet styles = window.currentTraceStyles();
    styles.reference.hidden = true;
    styles.reference.lineColor = QColor(0x11, 0x22, 0x33);
    window.setTraceStyles(styles);
    QApplication::processEvents();
    QMenu hidden_menu;
    logmag->fillContextMenu(&hidden_menu);
    QVERIFY(actionNamed(&hidden_menu, QStringLiteral("Show Reference")) == nullptr);

    controller->setCurrentAsReference();
    QApplication::processEvents();
    QVERIFY(entriesContainReference(logmag->traceStyleEntries()));
    QVERIFY(entriesContainReference(smith->traceStyleEntries()));
    QVERIFY(entriesContainReference(tdr->traceStyleEntries()));
    QCOMPARE(window.currentTraceStyles().reference.lineColor, QColor(0x11, 0x22, 0x33));
    QVERIFY(window.currentTraceStyles().reference.hidden);

    QMenu shown_menu;
    logmag->fillContextMenu(&shown_menu);
    QVERIFY(actionNamed(&shown_menu, QStringLiteral("Show Reference")) != nullptr);

    dialog = window.traceStyleDialog();
    list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(listContains(list, QStringLiteral("Reference Trace")));
    cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    cancel->click();
    QApplication::processEvents();

    controller->clearReference();
    QApplication::processEvents();
    QVERIFY(!entriesContainReference(logmag->traceStyleEntries()));
    QMenu cleared_menu;
    logmag->fillContextMenu(&cleared_menu);
    QVERIFY(actionNamed(&cleared_menu, QStringLiteral("Show Reference")) == nullptr);
    QCOMPARE(window.currentTraceStyles().reference.lineColor, QColor(0x11, 0x22, 0x33));
    QVERIFY(window.currentTraceStyles().reference.hidden);
}

void TestMatchLineColor::openTraceStyleDialogRefreshesReferenceWithoutClobberingCancel()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    window.showTraceStyleDialogForChart(chart);
    QApplication::processEvents();
    nanovna::TraceStyleDialog *dialog = window.findChild<nanovna::TraceStyleDialog *>();
    QVERIFY(dialog != nullptr);
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(list != nullptr);
    QVERIFY(!listContains(list, QStringLiteral("Reference")));

    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    QVERIFY(width != nullptr);
    width->setValue(4.5);
    QApplication::processEvents();
    const nanovna::TraceStyleSet snapshot = dialog->originalStyles();

    controller->setCurrentAsReference();
    QApplication::processEvents();
    list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(listContains(list, QStringLiteral("Reference")));
    QCOMPARE(dialog->originalStyles(), snapshot);

    controller->clearReference();
    QApplication::processEvents();
    list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(!listContains(list, QStringLiteral("Reference")));
    QCOMPARE(dialog->originalStyles(), snapshot);

    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, snapshot.primary.lineWidth);

    window.showTraceStyleDialog();
    QApplication::processEvents();
    dialog = window.findChild<nanovna::TraceStyleDialog *>();
    list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(!listContains(list, QStringLiteral("Reference Trace")));
    controller->setCurrentAsReference();
    QApplication::processEvents();
    list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(listContains(list, QStringLiteral("Reference Trace")));
}

void TestMatchLineColor::dialogMatchedColorFallsBackWhenSecondaryMissingOrPrimaryHidden()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    window.setChartPaneKind(1, nanovna::ChartKind::RealImagS11);
    QApplication::processEvents();
    QVERIFY(enableMatchLineColor(&window));

    nanovna::ChartWidget *reim = window.chartPane(1);
    QVERIFY(qobject_cast<nanovna::RealImagChart *>(reim) != nullptr);
    prepareChart(reim);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Secondary);
    emit controller->markersChanged();
    QApplication::processEvents();
    QCOMPARE(reim->resolvedFrequencyMarkerColor(1), window.currentTraceStyles().overlay.lineColor);

    window.showMarkerStyleDialogForChart(reim);
    QApplication::processEvents();
    nanovna::MarkerStyleDialog *dialog = window.findChild<nanovna::MarkerStyleDialog *>();
    QVERIFY(dialog != nullptr);
    auto *color = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("markerStyleColor"));
    QVERIFY(color != nullptr);
    QCOMPARE(color->color(), window.currentTraceStyles().overlay.lineColor);

    window.setChartPaneKind(1, nanovna::ChartKind::LogMagS11);
    QApplication::processEvents();
    nanovna::ChartWidget *logmag = window.chartPane(1);
    QVERIFY(logmag != nullptr);
    QCOMPARE(controller->markers().marker(1)->trace_slot, nanovna::MarkerTraceSlot::Secondary);
    QCOMPARE(logmag->resolvedFrequencyMarkerColor(1), window.currentTraceStyles().primary.lineColor);
    color = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("markerStyleColor"));
    QVERIFY(color != nullptr);
    QCOMPARE(color->color(), window.currentTraceStyles().primary.lineColor);
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("markerStyleList"));
    QCOMPARE(listIconColor(list, 0), window.currentTraceStyles().primary.lineColor);

    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();

    window.setChartPaneKind(1, nanovna::ChartKind::RealImagS11);
    QApplication::processEvents();
    QVERIFY(enableMatchLineColor(&window));
    reim = window.chartPane(1);
    QVERIFY(qobject_cast<nanovna::RealImagChart *>(reim) != nullptr);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Primary);
    emit controller->markersChanged();
    QApplication::processEvents();

    nanovna::TraceStyleSet styles = window.currentTraceStyles();
    styles.primary.hidden = true;
    window.setTraceStyles(styles);
    QApplication::processEvents();
    QCOMPARE(reim->resolvedFrequencyMarkerColor(1), window.currentTraceStyles().overlay.lineColor);

    window.showMarkerStyleDialogForChart(reim);
    QApplication::processEvents();
    dialog = window.findChild<nanovna::MarkerStyleDialog *>();
    color = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("markerStyleColor"));
    QVERIFY(color != nullptr);
    QCOMPARE(color->color(), window.currentTraceStyles().overlay.lineColor);
}

void TestMatchLineColor::dialogListIconUpdatesAfterTraceDrag()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    window.setChartPaneKind(1, nanovna::ChartKind::RealImagS11);
    QApplication::processEvents();
    QVERIFY(enableMatchLineColor(&window));

    nanovna::ChartWidget *reim = window.chartPane(1);
    QVERIFY(reim != nullptr);
    prepareChart(reim);
    window.showMarkerStyleDialogForChart(reim);
    QApplication::processEvents();
    nanovna::MarkerStyleDialog *dialog = window.findChild<nanovna::MarkerStyleDialog *>();
    QVERIFY(dialog != nullptr);
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("markerStyleList"));
    QVERIFY(list != nullptr);
    QCOMPARE(listIconColor(list, 0), window.currentTraceStyles().primary.lineColor);

    const QPoint from = markerPos(reim, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Secondary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(reim);
    const QPoint imag = markerPos(reim, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Primary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(reim);
    drag(reim, from, QPoint(from.x(), imag.y()));
    QCOMPARE(controller->markers().marker(1)->trace_slot, nanovna::MarkerTraceSlot::Secondary);
    QCOMPARE(reim->resolvedFrequencyMarkerColor(1), window.currentTraceStyles().overlay.lineColor);

    list = dialog->findChild<QListWidget *>(QStringLiteral("markerStyleList"));
    QCOMPARE(listIconColor(list, 0), window.currentTraceStyles().overlay.lineColor);
    auto *color = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("markerStyleColor"));
    QVERIFY(color != nullptr);
    QCOMPARE(color->color(), window.currentTraceStyles().overlay.lineColor);
}

void TestMatchLineColor::globalDialogMatchedColorFollowsReImDragAndHiddenPrimary()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    window.setChartPaneKind(1, nanovna::ChartKind::RealImagS11);
    QApplication::processEvents();
    QVERIFY(enableMatchLineColor(&window));

    nanovna::ChartWidget *smith = window.chartPane(0);
    nanovna::ChartWidget *reim = window.chartPane(1);
    QVERIFY(qobject_cast<nanovna::SmithChart *>(smith) != nullptr);
    QVERIFY(qobject_cast<nanovna::RealImagChart *>(reim) != nullptr);
    prepareChart(reim);

    window.showMarkerStyleDialog();
    QApplication::processEvents();
    nanovna::MarkerStyleDialog *dialog = window.findChild<nanovna::MarkerStyleDialog *>();
    QVERIFY(dialog != nullptr);
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("markerStyleList"));
    auto *color = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("markerStyleColor"));
    QVERIFY(list != nullptr);
    QVERIFY(color != nullptr);
    QCOMPARE(color->color(), window.currentTraceStyles().primary.lineColor);

    const QPoint from = markerPos(reim, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Secondary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(reim);
    const QPoint imag = markerPos(reim, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Primary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(reim);
    drag(reim, from, QPoint(from.x(), imag.y()));
    QCOMPARE(controller->markers().marker(1)->trace_slot, nanovna::MarkerTraceSlot::Secondary);
    QCOMPARE(reim->resolvedFrequencyMarkerColor(1), window.currentTraceStyles().overlay.lineColor);
    QCOMPARE(smith->resolvedFrequencyMarkerColor(1), window.currentTraceStyles().primary.lineColor);

    list = dialog->findChild<QListWidget *>(QStringLiteral("markerStyleList"));
    color = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("markerStyleColor"));
    QVERIFY(list != nullptr);
    QVERIFY(color != nullptr);
    QCOMPARE(color->color(), window.currentTraceStyles().overlay.lineColor);
    QCOMPARE(listIconColor(list, 0), window.currentTraceStyles().overlay.lineColor);

    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();

    QVERIFY(enableMatchLineColor(&window));
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Primary);
    emit controller->markersChanged();
    QApplication::processEvents();
    nanovna::TraceStyleSet styles = window.currentTraceStyles();
    styles.primary.hidden = true;
    window.setTraceStyles(styles);
    QApplication::processEvents();
    QCOMPARE(reim->resolvedFrequencyMarkerColor(1), window.currentTraceStyles().overlay.lineColor);

    window.showMarkerStyleDialog();
    QApplication::processEvents();
    dialog = window.findChild<nanovna::MarkerStyleDialog *>();
    color = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("markerStyleColor"));
    list = dialog->findChild<QListWidget *>(QStringLiteral("markerStyleList"));
    QVERIFY(color != nullptr);
    QVERIFY(list != nullptr);
    QCOMPARE(color->color(), window.currentTraceStyles().overlay.lineColor);
    QCOMPARE(listIconColor(list, 0), window.currentTraceStyles().overlay.lineColor);
}

void TestMatchLineColor::matchedMarkerFollowsTertiaryRightY()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    window.setChartPaneKind(1, nanovna::ChartKind::RealImagS11);
    QApplication::processEvents();
    QVERIFY(enableMatchLineColor(&window));

    nanovna::ChartWidget *reim = window.chartPane(1);
    auto *freq = qobject_cast<nanovna::FrequencyChart *>(reim);
    QVERIFY(freq != nullptr);
    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S11Phase;
    overlay.axis = nanovna::OverlayAxis::RightY;
    freq->setOverlaySettings(overlay);
    QApplication::processEvents();
    prepareChart(reim);

    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Tertiary);
    emit controller->markersChanged();
    QApplication::processEvents();
    QCOMPARE(controller->markers().marker(1)->trace_slot, nanovna::MarkerTraceSlot::Tertiary);
    QCOMPARE(reim->resolvedFrequencyMarkerColor(1), window.currentTraceStyles().tertiary.lineColor);

    window.showMarkerStyleDialogForChart(reim);
    QApplication::processEvents();
    nanovna::MarkerStyleDialog *dialog = window.findChild<nanovna::MarkerStyleDialog *>();
    auto *color = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("markerStyleColor"));
    QVERIFY(color != nullptr);
    QCOMPARE(color->color(), window.currentTraceStyles().tertiary.lineColor);
}

void TestMatchLineColor::themeSwitchUpdatesOpenMarkerStyleDialog()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();
    QVERIFY(enableMatchLineColor(&window));

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    window.showMarkerStyleDialogForChart(chart);
    QApplication::processEvents();
    nanovna::MarkerStyleDialog *dialog = window.findChild<nanovna::MarkerStyleDialog *>();
    QVERIFY(dialog != nullptr);
    QVERIFY(dialog->isVisible());
    auto *color = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("markerStyleColor"));
    QVERIFY(color != nullptr);
    const QColor dark = color->color();
    QCOMPARE(dark, nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Dark).lineColor);

    nanovna::DisplayLayout layout = window.currentDisplayLayout();
    layout.theme = nanovna::ChartThemeMode::Light;
    window.setDisplayLayout(layout);
    QApplication::processEvents();
    QVERIFY(dialog->isVisible());
    color = dialog->findChild<nanovna::ColorSwatchButton *>(QStringLiteral("markerStyleColor"));
    QVERIFY(color != nullptr);
    const QColor light = color->color();
    QCOMPARE(light, nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Light).lineColor);
    QVERIFY(light != dark);
    QCOMPARE(chart->resolvedFrequencyMarkerColor(1), light);
}

void TestMatchLineColor::clearReferenceWhileReferenceRowSelected()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    controller->setCurrentAsReference();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    window.showTraceStyleDialogForChart(chart);
    QApplication::processEvents();
    nanovna::TraceStyleDialog *dialog = window.findChild<nanovna::TraceStyleDialog *>();
    QVERIFY(dialog != nullptr);
    QVERIFY(selectTraceNamed(dialog, QStringLiteral("Reference")));
    QCOMPARE(dialog->selectedSlot(), nanovna::TraceStyleSlot::Reference);

    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    QVERIFY(width != nullptr);
    width->setValue(4.25);
    QApplication::processEvents();
    const nanovna::TraceStyleSet snapshot = dialog->originalStyles();

    controller->clearReference();
    QApplication::processEvents();
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(list != nullptr);
    QVERIFY(!listContains(list, QStringLiteral("Reference")));
    QVERIFY(dialog->selectedSlot() != nanovna::TraceStyleSlot::Reference);
    QCOMPARE(dialog->originalStyles(), snapshot);

    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().reference.lineWidth, snapshot.reference.lineWidth);
}

QTEST_MAIN(TestMatchLineColor)
#include "test_match_line_color.moc"
