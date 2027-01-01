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

#include "scenario_settings.hpp"
#include "typing_scenario.hpp"
#include "session/VnaController.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/FrequencyChart.hpp"
#include "ui/charts/MarkerHit.hpp"
#include "ui/charts/MarkerStyle.hpp"
#include "ui/charts/RealImagChart.hpp"
#include "ui/charts/SmithChart.hpp"
#include "ui/dialogs/MarkerStyleDialog.hpp"
#include "ui/main_window.hpp"
#include "ui/panels/MarkerControlWidget.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QtTest>

#include <cmath>

class TestMarkerDrag : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void hoverHitsVisibleMarkerOnly();
    void dragMovesFrequencyAndUpdatesPanel();
    void dragTransfersBetweenRealAndImag();
    void dragTransfersPrimaryAndRightYOverlay();
    void dragTransfersSmithS11AndS21();
    void rubberBandZoomAndPlainClick();
    void ctrlDragPansBelowZeroHz();
    void escapeCancelsRubberBand();
    void markerStyleDialogPreviewCancelResetAndTheme();
    void closeMainWindowRevertsUnconfirmedMarkerPreview();
    void jmpAxisCursorPreservedOnHover();
    void clickingMarkerDoesNotMoveTypedFrequency();
    void clickingImMarkerOnLogMagKeepsSecondary();
    void smithNearestPointTransfersS11AndS21();
    void flatRubberBandDragDoesNotZoom();
    void stackedAddedMarkerIsGrabbed();
    void openMarkerStyleDialogTracksAddRemove();
    void cancelDoesNotResurrectDeletedMarkerStyle();
    void markerStyleSizeAcceptsTypedDecimals();
    void smithTraceTransferUsesHysteresis();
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

void drag(QWidget *widget, const QPoint &from, const QPoint &to,
          Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QTest::mouseMove(widget, from);
    QApplication::processEvents();
    QTest::mousePress(widget, Qt::LeftButton, modifiers, from);
    QMouseEvent move(QEvent::MouseMove, QPointF(to), widget->mapToGlobal(to), Qt::NoButton, Qt::LeftButton,
                     modifiers);
    QApplication::sendEvent(widget, &move);
    QTest::mouseRelease(widget, Qt::LeftButton, modifiers, to);
    QApplication::processEvents();
}

QPoint markerPos(nanovna::ChartWidget *chart, int id)
{
    const nanovna::PixelPoint pixel = chart->frequencyMarkerPixel(id);
    return QPoint(static_cast<int>(std::lround(pixel.x)), static_cast<int>(std::lround(pixel.y)));
}

}  // namespace

void TestMarkerDrag::initTestCase()
{
    nanovna::scenario::isolateProcessSettings(QStringLiteral("test_marker_drag"));
}

void TestMarkerDrag::init()
{
    QSettings settings;
    settings.clear();
}

void TestMarkerDrag::hoverHitsVisibleMarkerOnly()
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
    const QPoint pos = markerPos(chart, 1);
    QTest::mouseMove(chart, pos);
    QApplication::processEvents();
    QVERIFY(chart->hoveredFrequencyMarker().valid);
    QCOMPARE(chart->hoveredFrequencyMarker().id, 1);

    controller->markers().setVisible(1, false);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(chart);
    QTest::mouseMove(chart, pos);
    QApplication::processEvents();
    QVERIFY(!chart->hoveredFrequencyMarker().valid || chart->hoveredFrequencyMarker().id != 1);

    controller->markers().setVisible(1, true);
    nanovna::TraceStyleSet styles = chart->traceStyles();
    styles.primary.hidden = true;
    chart->setTraceStyles(styles);
    QApplication::processEvents();
    QTest::mouseMove(chart, pos);
    QVERIFY(!chart->hoveredFrequencyMarker().valid);
}

void TestMarkerDrag::dragMovesFrequencyAndUpdatesPanel()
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
    const auto before = controller->markers().marker(1);
    QVERIFY(before.has_value());
    const QPoint from = markerPos(chart, 1);
    const nanovna::PlotRect plot = chart->plotRect();
    const QPoint to(static_cast<int>(plot.x + plot.width * 0.75), from.y());
    drag(chart, from, to);
    const auto after = controller->markers().marker(1);
    QVERIFY(after.has_value());
    QVERIFY(after->freq_hz != before->freq_hz);

    auto *freq = window.findChild<QLineEdit *>(QStringLiteral("markerFreq_M1"));
    QVERIFY(freq != nullptr);
    QVERIFY(!freq->text().isEmpty());

    nanovna::ChartWidget *other = window.chartPane(2);
    QVERIFY(other != nullptr);
    QCOMPARE(other->markers().marker(1)->freq_hz, after->freq_hz);
}

void TestMarkerDrag::dragTransfersBetweenRealAndImag()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    window.setChartPaneKind(1, nanovna::ChartKind::RealImagS11);
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    QCOMPARE(controller->markers().marker(1)->trace_slot, nanovna::MarkerTraceSlot::Primary);
    const QPoint from = markerPos(chart, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Secondary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(chart);
    const QPoint imag = markerPos(chart, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Primary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(chart);
    drag(chart, from, QPoint(from.x(), imag.y()));
    QCOMPARE(controller->markers().marker(1)->trace_slot, nanovna::MarkerTraceSlot::Secondary);
}

void TestMarkerDrag::dragTransfersPrimaryAndRightYOverlay()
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
    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S11Phase;
    overlay.axis = nanovna::OverlayAxis::RightY;
    chart->setOverlaySettings(overlay);
    QApplication::processEvents();
    prepareChart(chart);

    const QPoint from = markerPos(chart, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Secondary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(chart);
    const QPoint overlay_pos = markerPos(chart, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Primary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(chart);
    drag(chart, from, QPoint(from.x(), overlay_pos.y()));
    QCOMPARE(controller->markers().marker(1)->trace_slot, nanovna::MarkerTraceSlot::Secondary);
}

void TestMarkerDrag::dragTransfersSmithS11AndS21()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    auto *chart = qobject_cast<nanovna::SmithChart *>(window.chartPane(0));
    QVERIFY(chart != nullptr);
    chart->setOverlayS21(true);
    QApplication::processEvents();
    prepareChart(chart);

    const QPoint from = markerPos(chart, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Secondary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(chart);
    const QPoint s21 = markerPos(chart, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Primary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(chart);
    drag(chart, from, s21);
    QCOMPARE(controller->markers().marker(1)->trace_slot, nanovna::MarkerTraceSlot::Secondary);
}

void TestMarkerDrag::rubberBandZoomAndPlainClick()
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
    const nanovna::PlotRect plot = chart->plotRect();
    const double span_before = chart->viewport().xSpan();
    const QPoint empty(static_cast<int>(plot.x + plot.width * 0.35),
                       static_cast<int>(plot.y + plot.height * 0.25));
    QTest::mouseClick(chart, Qt::LeftButton, Qt::NoModifier, empty);
    QApplication::processEvents();
    QCOMPARE(chart->viewport().xSpan(), span_before);

    const QPoint end(empty.x() + 40, empty.y() + 30);
    drag(chart, empty, end);
    QVERIFY(chart->viewport().xSpan() < span_before);
}

void TestMarkerDrag::ctrlDragPansBelowZeroHz()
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
    nanovna::ChartAxisRange range = chart->cartesianAxisRange();
    range.autoRangeX = false;
    range.xMin = 5.0e4;
    range.xMax = 9.0e8;
    chart->applyCartesianAxisRange(range);
    QApplication::processEvents();
    const double span = chart->viewport().xSpan();
    const nanovna::PlotRect plot = chart->plotRect();
    const QPoint start(static_cast<int>(plot.x + plot.width * 0.5),
                       static_cast<int>(plot.y + plot.height * 0.5));
    const QPoint end(start.x() + static_cast<int>(plot.width), start.y());
    drag(chart, start, end, Qt::ControlModifier);
    QVERIFY(chart->viewport().xMin() < 0.0);
    QVERIFY(std::abs(chart->viewport().xSpan() - span) < 1.0);
}

void TestMarkerDrag::escapeCancelsRubberBand()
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
    const nanovna::PlotRect plot = chart->plotRect();
    const double span_before = chart->viewport().xSpan();
    const QPoint start(static_cast<int>(plot.x + 30.0), static_cast<int>(plot.y + 30.0));
    const QPoint mid(start.x() + 50, start.y() + 40);
    QTest::mousePress(chart, Qt::LeftButton, Qt::NoModifier, start);
    QMouseEvent move(QEvent::MouseMove, QPointF(mid), chart->mapToGlobal(mid), Qt::NoButton, Qt::LeftButton,
                     Qt::NoModifier);
    QApplication::sendEvent(chart, &move);
    QVERIFY(chart->rubberBandActive());
    QTest::keyClick(&window, Qt::Key_Escape);
    QApplication::processEvents();
    QVERIFY(!chart->rubberBandActive());
    QTest::mouseRelease(chart, Qt::LeftButton, Qt::NoModifier, mid);
    QCOMPARE(chart->viewport().xSpan(), span_before);
}

void TestMarkerDrag::markerStyleDialogPreviewCancelResetAndTheme()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);

    QVERIFY(window.findChild<QPushButton *>(QStringLiteral("markerStyle")) != nullptr);
    bool found_menu = false;
    for (QAction *action : window.findChildren<QAction *>()) {
        if (action->text() == QStringLiteral("Marker Style…")) {
            found_menu = true;
        }
    }
    QVERIFY(found_menu);

    nanovna::MarkerStyleDialog *dialog = window.markerStyleDialog();
    QVERIFY(dialog != nullptr);
    auto *size = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("markerStyleSize"));
    auto *shape = dialog->findChild<QComboBox *>(QStringLiteral("markerStyleShape"));
    QVERIFY(size != nullptr);
    QVERIFY(shape != nullptr);
    size->setValue(12.5);
    shape->setCurrentIndex(shape->findData(static_cast<int>(nanovna::MarkerShape::Circle)));
    QApplication::processEvents();
    QCOMPARE(controller->markers().marker(1)->size, 12.5);
    QCOMPARE(controller->markers().marker(1)->shape, nanovna::MarkerShape::Circle);

    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QCOMPARE(controller->markers().marker(1)->size, nanovna::kFrequencyMarkerSizeDefault);
    QCOMPARE(controller->markers().marker(1)->shape, nanovna::MarkerShape::Triangle);

    dialog = window.markerStyleDialog();
    auto *reset = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleReset"));
    size = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("markerStyleSize"));
    size->setValue(14.0);
    QApplication::processEvents();
    reset->click();
    QApplication::processEvents();
    QCOMPARE(controller->markers().marker(1)->size, nanovna::kFrequencyMarkerSizeDefault);

    auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleOk"));
    ok->click();
    QApplication::processEvents();

    const QColor dark = controller->markers().marker(1)->color;
    nanovna::DisplayLayout layout = window.currentDisplayLayout();
    layout.theme = nanovna::ChartThemeMode::Light;
    window.setDisplayLayout(layout);
    QApplication::processEvents();
    QVERIFY(controller->markers().marker(1)->color != dark);
}

void TestMarkerDrag::closeMainWindowRevertsUnconfirmedMarkerPreview()
{
    QSettings settings;
    settings.clear();
    auto *window = new nanovna::MainWindow();
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *controller = window->findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    nanovna::MarkerStyleDialog *dialog = window->markerStyleDialog();
    auto *size = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("markerStyleSize"));
    size->setValue(15.0);
    QApplication::processEvents();
    QCOMPARE(controller->markers().marker(1)->size, 15.0);
    window->close();
    QApplication::processEvents();
    delete window;

    nanovna::MainWindow restored;
    auto *restored_controller = restored.findChild<nanovna::VnaController *>();
    QVERIFY(restored_controller != nullptr);
    QCOMPARE(restored_controller->markers().marker(1)->size, nanovna::kFrequencyMarkerSizeDefault);
}

void TestMarkerDrag::jmpAxisCursorPreservedOnHover()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    auto *chart = qobject_cast<nanovna::FrequencyChart *>(window.chartPane(1));
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    const nanovna::PlotRect plot = chart->plotRect();
    const QPoint x_lower(static_cast<int>(plot.x + plot.width / 6.0),
                         static_cast<int>(plot.y + plot.height + 8.0));
    const QPoint x_middle(static_cast<int>(plot.x + plot.width * 0.5),
                          static_cast<int>(plot.y + plot.height + 8.0));
    const QPoint y_upper(static_cast<int>(plot.x - 8.0),
                         static_cast<int>(plot.y + plot.height / 6.0));
    QTest::mouseMove(chart, x_lower);
    QApplication::processEvents();
    QCOMPARE(chart->cursor().shape(), Qt::SizeHorCursor);
    QTest::mouseMove(chart, x_middle);
    QApplication::processEvents();
    QCOMPARE(chart->cursor().shape(), Qt::OpenHandCursor);
    QTest::mouseMove(chart, y_upper);
    QApplication::processEvents();
    QCOMPARE(chart->cursor().shape(), Qt::SizeVerCursor);
}

void TestMarkerDrag::clickingMarkerDoesNotMoveTypedFrequency()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    controller->markers().setFrequency(1, 10300000);
    emit controller->markersChanged();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    const QPoint pos = markerPos(chart, 1);
    QTest::mouseClick(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QApplication::processEvents();
    QCOMPARE(controller->markers().marker(1)->freq_hz, std::int64_t{10300000});
}

void TestMarkerDrag::clickingImMarkerOnLogMagKeepsSecondary()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    window.setChartPaneKind(1, nanovna::ChartKind::RealImagS11);
    QApplication::processEvents();
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Secondary);
    emit controller->markersChanged();
    QApplication::processEvents();

    window.setChartPaneKind(1, nanovna::ChartKind::LogMagS11);
    QApplication::processEvents();
    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    const QPoint pos = markerPos(chart, 1);
    QTest::mouseClick(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QApplication::processEvents();
    QCOMPARE(controller->markers().marker(1)->trace_slot, nanovna::MarkerTraceSlot::Secondary);

    const QPoint to(pos.x() + 24, pos.y());
    drag(chart, pos, to);
    QCOMPARE(controller->markers().marker(1)->trace_slot, nanovna::MarkerTraceSlot::Secondary);
}

void TestMarkerDrag::smithNearestPointTransfersS11AndS21()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    auto *chart = qobject_cast<nanovna::SmithChart *>(window.chartPane(0));
    QVERIFY(chart != nullptr);
    chart->setOverlayS21(true);
    QApplication::processEvents();
    prepareChart(chart);
    const QPoint from = markerPos(chart, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Secondary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(chart);
    const QPoint s21 = markerPos(chart, 1);
    controller->markers().setTraceSlot(1, nanovna::MarkerTraceSlot::Primary);
    emit controller->markersChanged();
    QApplication::processEvents();
    prepareChart(chart);
    drag(chart, from, s21);
    QCOMPARE(controller->markers().marker(1)->trace_slot, nanovna::MarkerTraceSlot::Secondary);
}

void TestMarkerDrag::flatRubberBandDragDoesNotZoom()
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
    const nanovna::PlotRect plot = chart->plotRect();
    const double x_span = chart->viewport().xSpan();
    const double y_span = chart->viewport().ySpan();
    const QPoint start(static_cast<int>(plot.x + 40.0), static_cast<int>(plot.y + plot.height * 0.4));
    drag(chart, start, QPoint(start.x() + 120, start.y() + 1));
    QCOMPARE(chart->viewport().xSpan(), x_span);
    QCOMPARE(chart->viewport().ySpan(), y_span);
}

void TestMarkerDrag::stackedAddedMarkerIsGrabbed()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();
    const auto m2 = controller->markers().marker(2);
    QVERIFY(m2.has_value());
    controller->markers().addMarker(m2->freq_hz);
    emit controller->markersChanged();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    const QPoint pos = markerPos(chart, 3);
    QTest::mouseMove(chart, pos);
    QApplication::processEvents();
    QVERIFY(chart->hoveredFrequencyMarker().valid);
    QCOMPARE(chart->hoveredFrequencyMarker().id, 3);
}

void TestMarkerDrag::openMarkerStyleDialogTracksAddRemove()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    nanovna::MarkerStyleDialog *dialog = window.markerStyleDialog();
    QVERIFY(dialog != nullptr);
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("markerStyleList"));
    QVERIFY(list != nullptr);
    QCOMPARE(list->count(), 2);

    auto *add = window.findChild<QPushButton *>(QStringLiteral("markerAdd"));
    QVERIFY(add != nullptr);
    add->click();
    QApplication::processEvents();
    QCOMPARE(list->count(), 3);

    auto *remove = window.findChild<QPushButton *>(QStringLiteral("markerRemove"));
    QVERIFY(remove != nullptr);
    remove->click();
    QApplication::processEvents();
    QCOMPARE(list->count(), 2);
}

void TestMarkerDrag::cancelDoesNotResurrectDeletedMarkerStyle()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);

    auto *add = window.findChild<QPushButton *>(QStringLiteral("markerAdd"));
    QVERIFY(add != nullptr);
    add->click();
    QApplication::processEvents();
    QCOMPARE(controller->markers().markers().size(), std::size_t{3});

    nanovna::MarkerStyleDialog *dialog = window.markerStyleDialog();
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("markerStyleList"));
    QVERIFY(list != nullptr);
    list->setCurrentRow(2);
    auto *size = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("markerStyleSize"));
    QVERIFY(size != nullptr);
    size->setValue(17.0);
    QApplication::processEvents();
    auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleOk"));
    QVERIFY(ok != nullptr);
    ok->click();
    QApplication::processEvents();
    QCOMPARE(controller->markers().marker(3)->size, 17.0);

    auto *remove = window.findChild<QPushButton *>(QStringLiteral("markerRemove"));
    QVERIFY(remove != nullptr);
    remove->click();
    QApplication::processEvents();
    add->click();
    QApplication::processEvents();
    const auto added = controller->markers().markers().back();
    QCOMPARE(added.size, nanovna::kFrequencyMarkerSizeDefault);

    dialog = window.markerStyleDialog();
    size = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("markerStyleSize"));
    size->setValue(16.0);
    QApplication::processEvents();
    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QCOMPARE(controller->markers().markers().back().size, nanovna::kFrequencyMarkerSizeDefault);

    nanovna::DisplayLayout layout = window.currentDisplayLayout();
    layout.theme = nanovna::ChartThemeMode::Light;
    window.setDisplayLayout(layout);
    QApplication::processEvents();
    const auto &markers = controller->markers().markers();
    QCOMPARE(markers.back().color,
             nanovna::defaultFrequencyMarkerColor(nanovna::ChartThemeMode::Light,
                                                  static_cast<int>(markers.size() - 1)));
}

QString typeMarkerSize(QDoubleSpinBox *size, const QString &text, nanovna::VnaController *controller,
                       bool sweep_between_keys)
{
    if (size == nullptr) {
        return QStringLiteral("missing spin markerStyleSize");
    }
    auto *edit = size->findChild<QLineEdit *>();
    if (edit == nullptr) {
        return QStringLiteral("markerStyleSize has no line edit");
    }
    nanovna::scenario::TypingRequest request;
    request.field.widget = size;
    request.field.name = QStringLiteral("markerStyleSize");
    request.field.committed_updates_per_key = true;
    request.text = text;
    request.require_committed_unchanged = false;
    if (sweep_between_keys && controller != nullptr) {
        request.interrupt = [controller]() -> QString {
            controller->setLiveSweep(sampleS11(), sampleS21());
            QApplication::processEvents();
            return {};
        };
    }
    return nanovna::scenario::typeOneKeyAtATime(request);
}

void TestMarkerDrag::markerStyleSizeAcceptsTypedDecimals()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    nanovna::MarkerStyleDialog *dialog = window.markerStyleDialog();
    QVERIFY(dialog != nullptr);
    auto *size = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("markerStyleSize"));
    QVERIFY(size != nullptr);

    const QString typed_75 = typeMarkerSize(size, QStringLiteral("7.5"), controller, false);
    QVERIFY2(typed_75.isEmpty(), qPrintable(typed_75));
    QCOMPARE(size->value(), 7.5);
    QCOMPARE(controller->markers().marker(1)->size, 7.5);

    const QString typed_125 = typeMarkerSize(size, QStringLiteral("12.5"), controller, false);
    QVERIFY2(typed_125.isEmpty(), qPrintable(typed_125));
    QCOMPARE(size->value(), 12.5);
    QCOMPARE(controller->markers().marker(1)->size, 12.5);

    const QString typed_75_sweep = typeMarkerSize(size, QStringLiteral("7.5"), controller, true);
    QVERIFY2(typed_75_sweep.isEmpty(), qPrintable(typed_75_sweep));
    QCOMPARE(size->value(), 7.5);
    QCOMPARE(controller->markers().marker(1)->size, 7.5);

    const QString typed_125_sweep = typeMarkerSize(size, QStringLiteral("12.5"), controller, true);
    QVERIFY2(typed_125_sweep.isEmpty(), qPrintable(typed_125_sweep));
    QCOMPARE(size->value(), 12.5);
    QCOMPARE(controller->markers().marker(1)->size, 12.5);
}

void TestMarkerDrag::smithTraceTransferUsesHysteresis()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    auto *chart = qobject_cast<nanovna::SmithChart *>(window.chartPane(0));
    QVERIFY(chart != nullptr);
    chart->setOverlayS21(true);
    QApplication::processEvents();
    prepareChart(chart);

    const nanovna::PlotRect plot = chart->plotRect();
    bool held_current = false;
    bool chose_primary = false;
    bool chose_secondary = false;
    const int x0 = static_cast<int>(std::floor(plot.x));
    const int y0 = static_cast<int>(std::floor(plot.y));
    const int x1 = static_cast<int>(std::ceil(plot.x + plot.width));
    const int y1 = static_cast<int>(std::ceil(plot.y + plot.height));
    for (int y = y0; y <= y1; y += 2) {
        for (int x = x0; x <= x1; x += 2) {
            std::int64_t freq = 0;
            nanovna::MarkerTraceSlot from_primary = nanovna::MarkerTraceSlot::Primary;
            nanovna::MarkerTraceSlot from_secondary = nanovna::MarkerTraceSlot::Secondary;
            chart->snapMarkerDrag(static_cast<double>(x), static_cast<double>(y),
                                  nanovna::MarkerTraceSlot::Primary, &freq, &from_primary);
            chart->snapMarkerDrag(static_cast<double>(x), static_cast<double>(y),
                                  nanovna::MarkerTraceSlot::Secondary, &freq, &from_secondary);
            if (from_primary == nanovna::MarkerTraceSlot::Primary
                && from_secondary == nanovna::MarkerTraceSlot::Secondary) {
                held_current = true;
            }
            if (from_primary == nanovna::MarkerTraceSlot::Primary
                && from_secondary == nanovna::MarkerTraceSlot::Primary) {
                chose_primary = true;
            }
            if (from_primary == nanovna::MarkerTraceSlot::Secondary
                && from_secondary == nanovna::MarkerTraceSlot::Secondary) {
                chose_secondary = true;
            }
        }
    }
    QVERIFY(held_current);
    QVERIFY(chose_primary);
    QVERIFY(chose_secondary);
}

QTEST_MAIN(TestMarkerDrag)
#include "test_marker_drag.moc"
