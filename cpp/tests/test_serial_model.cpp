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

#include "hardware/MockTransport.h"
#include "session/VnaController.hpp"
#include "ui/panels/SerialControlWidget.hpp"
#include "mock_devices.hpp"

#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QtTest>

#include <memory>

class TestSerialModel : public QObject
{
    Q_OBJECT

private slots:
    void modelComboDefaultsAndEmitsOverride();
    void modelComboDisabledWhileConnectingAndConnected();
    void connectPassesSelectedVna6000Override();
    void connectedRefreshDoesNotSpinAndAllowsPoints201();
};

void TestSerialModel::modelComboDefaultsAndEmitsOverride()
{
    nanovna::VnaController controller;
    nanovna::SerialControlWidget widget(&controller);
    auto *model = widget.findChild<QComboBox *>(QStringLiteral("serialModel"));
    QVERIFY(model != nullptr);
    QCOMPARE(model->count(), 5);
    QCOMPARE(model->itemText(0), QStringLiteral("Auto-detect"));
    QCOMPARE(model->itemText(1), QStringLiteral("NanoVNA / H4 (V1)"));
    QCOMPARE(model->itemText(2), QStringLiteral("NanoVNA-V2 / S-A-A-2"));
    QCOMPARE(model->itemText(3), QStringLiteral("NanoRFE VNA6000 (6 GHz)"));
    QCOMPARE(model->itemText(4), QStringLiteral("LiteVNA 64 / 67 (6.3 GHz)"));
    QCOMPARE(widget.driverOverride(), nanovna::VnaDriverOverride::Auto);
    QVERIFY(!model->isEnabled());
    QVERIFY(model->toolTip().contains(QStringLiteral("Auto-detect")));
    QVERIFY(model->toolTip().contains(QStringLiteral("VNA6000")));
    QVERIFY(model->toolTip().contains(QStringLiteral("serial VNAs only")));

    QSignalSpy spy(&widget, &nanovna::SerialControlWidget::driverOverrideChanged);
    widget.setDriverOverride(nanovna::VnaDriverOverride::VNA6000);
    QCOMPARE(widget.driverOverride(), nanovna::VnaDriverOverride::VNA6000);
    QCOMPARE(spy.count(), 0);

    model->setCurrentIndex(4);
    QCOMPARE(widget.driverOverride(), nanovna::VnaDriverOverride::LiteVNA64);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(0).value<nanovna::VnaDriverOverride>(),
             nanovna::VnaDriverOverride::LiteVNA64);
}

void TestSerialModel::modelComboDisabledWhileConnectingAndConnected()
{
    nanovna::VnaController controller;
    nanovna::SerialControlWidget widget(&controller);
    auto *model = widget.findChild<QComboBox *>(QStringLiteral("serialModel"));
    auto *port = widget.findChild<QComboBox *>(QStringLiteral("serialPort"));
    auto *connect = widget.findChild<QPushButton *>(QStringLiteral("serialConnect"));
    QVERIFY(model != nullptr);
    QVERIFY(port != nullptr);
    QVERIFY(connect != nullptr);
    QVERIFY(!model->isEnabled());
    QVERIFY(port->isEnabled());

    widget.setDriverOverride(nanovna::VnaDriverOverride::VNA6000);
    controller.connectReplay();
    widget.refresh();
    QVERIFY(!model->isEnabled());
    QCOMPARE(model->isEnabled(), port->isEnabled());

    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    widget.refresh();
    QVERIFY(controller.isConnected());
    QVERIFY(!model->isEnabled());
    QCOMPARE(model->isEnabled(), port->isEnabled());
    QCOMPARE(widget.driverOverride(), nanovna::VnaDriverOverride::VNA6000);

    connect->click();
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isConnected(), 5000);
    widget.refresh();
    QVERIFY(!model->isEnabled());
    QVERIFY(port->isEnabled());
    QCOMPARE(widget.driverOverride(), nanovna::VnaDriverOverride::VNA6000);
}

void TestSerialModel::connectPassesSelectedVna6000Override()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V2Device>();
    device->hw_rev = 5;
    controller.setTransportFactory([device](const QString &port_name) {
        auto transport = std::make_unique<nanovna::MockTransport>(port_name);
        device->attach(*transport);
        return transport;
    });

    nanovna::SerialControlWidget widget(&controller);
    widget.setDriverOverride(nanovna::VnaDriverOverride::VNA6000);
    QCOMPARE(widget.driverOverride(), nanovna::VnaDriverOverride::VNA6000);

    controller.connectToPort(QStringLiteral("mock-vna6000"), widget.driverOverride());
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    QCOMPARE(controller.driverOverride(), nanovna::VnaDriverOverride::VNA6000);
    QCOMPARE(controller.deviceInfo().name, QStringLiteral("VNA6000"));
    QCOMPARE(controller.deviceInfo().max_freq_hz, std::int64_t{6000000000});
    widget.refresh();
    bool saw_limits = false;
    for (QLabel *label : widget.findChildren<QLabel *>()) {
        if (label->text().contains(QStringLiteral("VNA6000"))
            && label->text().contains(QStringLiteral("GHz"))) {
            saw_limits = true;
            break;
        }
    }
    QVERIFY(saw_limits);
    controller.disconnectDevice();
}

void TestSerialModel::connectedRefreshDoesNotSpinAndAllowsPoints201()
{
    nanovna::VnaController controller;
    nanovna::SerialControlWidget widget(&controller);
    widget.show();
    controller.connectReplay();
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    widget.refresh();

    QSignalSpy info_spy(&controller, &nanovna::VnaController::deviceInfoChanged);
    QTest::qWait(250);
    QVERIFY2(info_spy.count() < 8,
             qPrintable(QStringLiteral("idle deviceInfoChanged count %1").arg(info_spy.count())));

    auto *points = widget.findChild<QSpinBox *>(QStringLiteral("serialPoints"));
    QVERIFY(points != nullptr);
    points->setFocus();
    points->setValue(201);
    QCOMPARE(widget.points(), 201);
    QTest::qWait(50);
    QCOMPARE(widget.points(), 201);
    QMetaObject::invokeMethod(points, "editingFinished");
    QTRY_COMPARE_WITH_TIMEOUT(controller.deviceInfo().datapoints, 201, 5000);
    QCOMPARE(widget.points(), 201);
    controller.disconnectDevice();
}

QTEST_MAIN(TestSerialModel)
#include "test_serial_model.moc"
