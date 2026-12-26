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

#include "ui/dialogs/AnalysisDialog.hpp"

#include "session/AnalysisReport.hpp"
#include "session/VnaController.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace nanovna {

AnalysisDialog::AnalysisDialog(VnaController *controller, QWidget *parent)
    : QDialog(parent)
    , controller_(controller)
{
    setWindowTitle(QStringLiteral("Sweep analysis"));
    resize(520, 420);
    auto *layout = new QVBoxLayout(this);
    kind_combo_ = new QComboBox(this);
    kind_combo_->setObjectName(QStringLiteral("analysisKind"));
    kind_combo_->setToolTip(QStringLiteral("Choose the analysis to run on the current sweep"));
    for (int i = 0; i <= static_cast<int>(AnalysisKind::CableLoss); ++i) {
        kind_combo_->addItem(analysisKindName(static_cast<AnalysisKind>(i)), i);
    }
    layout->addWidget(kind_combo_);
    auto *run_btn = new QPushButton(QStringLiteral("Run analysis"), this);
    run_btn->setObjectName(QStringLiteral("analysisRun"));
    run_btn->setToolTip(QStringLiteral("Run the selected analysis on the current sweep"));
    layout->addWidget(run_btn);
    results_ = new QPlainTextEdit(this);
    results_->setObjectName(QStringLiteral("analysisResults"));
    results_->setToolTip(QStringLiteral("Analysis results for the current sweep"));
    results_->setReadOnly(true);
    layout->addWidget(results_, 1);
    auto *close = new QDialogButtonBox(QDialogButtonBox::Close, this);
    if (QPushButton *close_btn = close->button(QDialogButtonBox::Close)) {
        close_btn->setToolTip(QStringLiteral("Close the analysis dialog"));
    }
    layout->addWidget(close);
    connect(run_btn, &QPushButton::clicked, this, &AnalysisDialog::run);
    connect(close, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void AnalysisDialog::run()
{
    if (controller_ == nullptr) {
        results_->setPlainText(QStringLiteral("No controller."));
        return;
    }
    std::int64_t marker_freq = 0;
    if (!controller_->markers().markers().empty()) {
        marker_freq = controller_->markers().markers().front().freq_hz;
    }
    const auto kind = static_cast<AnalysisKind>(kind_combo_->currentData().toInt());
    results_->setPlainText(
        runAnalysis(kind, controller_->liveS11(), controller_->liveS21(), marker_freq));
}

}  // namespace nanovna
