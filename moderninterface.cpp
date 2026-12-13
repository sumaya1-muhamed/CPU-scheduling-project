#include "moderninterface.h"

#include "Process.h"
#include "Scheduler.h"
#include "Results.h"

#include <QtWidgets>
#include <QPainter>
#include <QSignalBlocker>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace {

QLabel *makeLabel(const QString &text, const char *style = nullptr)
{
    auto *item = new QLabel(text);
    if (style)
        item->setObjectName(QString::fromLatin1(style));
    return item;
}

QFrame *makeCard(const char *style, QVBoxLayout *&layout)
{
    auto *frame = new QFrame;
    frame->setObjectName(QString::fromLatin1(style));
    layout = new QVBoxLayout(frame);
    layout->setContentsMargins(20, 15, 20, 15);
    layout->setSpacing(9);
    return frame;
}

QString processName(int index)
{
    return index < 0 ? QStringLiteral("Idle") : QStringLiteral("P%1").arg(index + 1);
}

} // namespace

class ModernChart : public QWidget
{
public:
    explicit ModernChart(QWidget *parent = nullptr) : QWidget(parent)
    {
        setFixedHeight(83);
    }

    void setDarkMode(bool enabled)
    {
        darkMode = enabled;
        update();
    }

    void setSlices(const std::vector<ModernInterface::ChartSlice> &newSlices)
    {
        slices = newSlices;
        progress = 0;
        update();
    }

    void resizeFor(int viewportWidth)
    {
        positions.clear();
        positions.push_back(24.0);
        const int available = std::max(1, viewportWidth - 48);
        const int total = slices.empty() ? 1 : slices.back().end;
        for (const auto &slice : slices) {
            const double proportional = available *
                (double(slice.end - slice.start) / double(total));
            positions.push_back(positions.back() + std::max(52.0, proportional));
        }
        setFixedWidth(std::max(viewportWidth,
                               int(std::ceil(positions.back())) + 24));
        update();
    }

    void reveal(double value)
    {
        progress = value;
        update();
    }

    int playhead() const
    {
        if (slices.empty() || positions.size() != slices.size() + 1)
            return 0;
        const int index = std::min(int(progress), int(slices.size()) - 1);
        return int(positions[index] + (progress - index) *
                   (positions[index + 1] - positions[index]));
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QColor ink(darkMode ? "#edf6ee" : "#182e28");
        painter.setPen(ink);

        if (slices.empty() || positions.size() != slices.size() + 1) {
            painter.drawText(rect(), Qt::AlignCenter,
                             "Run a schedule to see the timeline.");
            return;
        }

        const char *colors[][6] = {
            {"#dce5e8", "#e9dfd9", "#dde8de", "#e6e0ea", "#ede6d6", "#dce8ed"},
            {"#36464d", "#50433e", "#35463d", "#494150", "#4c4639", "#354950"}
        };
        const QColor sliceBorder(darkMode ? "#779389" : "#96ad9f");
        const QColor idle(darkMode ? "#41504c" : "#dce4e0");
        painter.setFont(QFont("Segoe UI", 9, QFont::DemiBold));

        const auto start = std::lower_bound(positions.begin(), positions.end(),
                                            double(event->rect().left()));
        const int first = std::max(0, int(start - positions.begin()) - 1);
        for (int i = first; i < int(slices.size()) &&
             positions[i] <= event->rect().right() + 25; ++i) {
            const auto &slice = slices[i];
            const QRectF bar(positions[i], 8,
                             positions[i + 1] - positions[i] - 2, 43);
            if (progress < i)
                break;

            const double fraction = std::clamp(progress - i, 0.0, 1.0);
            if (fraction > 0) {
                painter.save();
                painter.setClipRect(QRectF(bar.left(), bar.top() - 1,
                                           bar.width() * fraction + 1, 45));
                painter.setBrush(slice.process < 0
                                     ? idle
                                     : QColor(colors[darkMode][slice.process % 6]));
                painter.setPen(sliceBorder);
                painter.drawRoundedRect(bar, 6, 6);
                painter.restore();
            }

            painter.setPen(ink);
            if (fraction > 0.55)
                painter.drawText(bar, Qt::AlignCenter, processName(slice.process));
            if (progress >= i) {
                painter.drawText(QRectF(bar.left() - 24, 57, 48, 20),
                                 Qt::AlignCenter, QString::number(slice.start));
            }
            if (i + 1 == int(slices.size()) && fraction == 1) {
                painter.drawText(QRectF(positions.back() - 24, 57, 48, 20),
                                 Qt::AlignCenter, QString::number(slice.end));
            }
        }
    }

private:
    std::vector<ModernInterface::ChartSlice> slices;
    std::vector<double> positions;
    double progress = 0;
    bool darkMode = false;
};

ModernInterface::ModernInterface(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("window");
    setAttribute(Qt::WA_StyledBackground, true);
    setAutoFillBackground(true);
    setMinimumSize(760, 640);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(30, 20, 30, 22);
    root->setSpacing(11);

    auto *top = new QHBoxLayout;
    top->addWidget(makeLabel("CPU Scheduling Simulator", "title"), 1);
    themeToggle = new QPushButton("Dark mode");
    themeToggle->setCheckable(true);
    top->addWidget(themeToggle);
    root->addLayout(top);

    QVBoxLayout *inputLayout = nullptr;
    root->addWidget(makeCard("inputCard", inputLayout));

    auto *inputHeader = new QHBoxLayout;
    inputHeader->addWidget(makeLabel("Processes", "heading"));
    inputHeader->addStretch();
    auto *example = new QPushButton("Load example");
    auto *add = new QPushButton("+ Add process");
    auto *remove = new QPushButton("Remove selected");
    inputHeader->addWidget(example);
    inputHeader->addWidget(add);
    inputHeader->addWidget(remove);
    inputLayout->addLayout(inputHeader);

    table = new QTableWidget(0, 4);
    table->setHorizontalHeaderLabels({"Process", "Arrival time", "Burst time", "Priority"});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(34);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setAlternatingRowColors(true);
    auto fitProcessTable = [this] {
        const int rows = std::clamp(table->rowCount(), 1, 5);
        table->setFixedHeight(table->horizontalHeader()->sizeHint().height()
            + rows * table->verticalHeader()->defaultSectionSize()
            + 2 * table->frameWidth() + 2);
    };
    connect(table->model(), &QAbstractItemModel::rowsInserted, this,
            [fitProcessTable](const QModelIndex &, int, int) { fitProcessTable(); });
    connect(table->model(), &QAbstractItemModel::rowsRemoved, this,
            [fitProcessTable](const QModelIndex &, int, int) { fitProcessTable(); });
    connect(table->model(), &QAbstractItemModel::modelReset, this, fitProcessTable);
    connect(table->horizontalHeader(), &QHeaderView::geometriesChanged,
            this, fitProcessTable);
    fitProcessTable();
    inputLayout->addWidget(table);

    auto *controls = new QHBoxLayout;
    controls->addWidget(makeLabel("Algorithm"));
    algorithm = new QComboBox;
    algorithm->addItems({"FCFS", "SJF", "SRTF", "Priority", "Round Robin"});
    controls->addWidget(algorithm);
    quantumLabel = makeLabel("Quantum");
    controls->addWidget(quantumLabel);
    quantum = new QSpinBox;
    quantum->setRange(1, 500);
    quantum->setValue(2);
    controls->addWidget(quantum);
    hint = makeLabel("", "muted");
    controls->addWidget(hint, 1);
    auto *run = new QPushButton("Run simulation");
    run->setObjectName("primary");
    controls->addWidget(run);
    inputLayout->addLayout(controls);

    QVBoxLayout *outputLayout = nullptr;
    root->addWidget(makeCard("outputCard", outputLayout));
    auto *chartHeader = new QHBoxLayout;
    chartHeader->addWidget(makeLabel("Gantt chart", "heading"));
    chartHeader->addStretch();
    status = makeLabel("Ready", "muted");
    chartHeader->addWidget(status);
    outputLayout->addLayout(chartHeader);

    scroll = new QScrollArea;
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFixedHeight(100);
    scroll->viewport()->installEventFilter(this);
    chart = new ModernChart;
    scroll->setWidget(chart);
    outputLayout->addWidget(scroll);

    auto *averages = new QHBoxLayout;
    waiting = makeLabel("Avg Waiting  <b>--</b>", "metric");
    turnaround = makeLabel("Avg Turnaround  <b>--</b>", "metric");
    waiting->setTextFormat(Qt::RichText);
    turnaround->setTextFormat(Qt::RichText);
    averages->addWidget(waiting);
    averages->addWidget(turnaround);
    averages->addStretch();
    outputLayout->addLayout(averages);

    auto *playback = new QHBoxLayout;
    play = new QPushButton("Play");
    step = new QPushButton("Next step");
    auto *restart = new QPushButton("Restart");
    playback->addWidget(play);
    playback->addWidget(step);
    playback->addWidget(restart);

    auto *resultsToggle = new QPushButton("Show process results");
    resultsToggle->setCheckable(true);
    playback->addWidget(resultsToggle);
    playback->addStretch();
    outputLayout->addLayout(playback);

    results = new QTableWidget(0, 4);
    results->setHorizontalHeaderLabels({"Process", "Completion", "Waiting", "Turnaround"});
    results->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    results->verticalHeader()->hide();
    results->setEditTriggers(QAbstractItemView::NoEditTriggers);
    results->setFixedHeight(166);
    results->hide();
    outputLayout->addWidget(results);
    root->addStretch();

    connect(resultsToggle, &QPushButton::toggled, this, [this, resultsToggle](bool open) {
        results->setVisible(open);
        resultsToggle->setText(open ? "Hide process results" : "Show process results");
    });

    animation.setDuration(650);
    animation.setEasingCurve(QEasingCurve::OutCubic);
    nextSliceTimer.setSingleShot(true);
    nextSliceTimer.setInterval(220);
    connect(&nextSliceTimer, &QTimer::timeout, this, [this] { advance(); });
    connect(&animation, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &value) {
        position = value.toDouble();
        chart->reveal(position);
        if (chart->playhead() >= scroll->viewport()->width() - 24)
            scroll->ensureVisible(chart->playhead(), 20, 28, 0);
        const int current = int(std::ceil(position));
        status->setText(QString("Step %1 / %2")
                        .arg(current).arg(int(slices.size())));
    });
    connect(&animation, &QVariantAnimation::finished, this, [this] {
        if (position >= slices.size()) {
            playing = false;
            updateButtons();
        } else if (playing) {
            nextSliceTimer.start();
        }
    });

    connect(run, &QPushButton::clicked, this, [this] { calculate(); });
    connect(example, &QPushButton::clicked, this, [this] { loadExample(); });
    connect(add, &QPushButton::clicked, this, [this] {
        addProcess(0, 1, 0);
        table->selectRow(table->rowCount() - 1);
        invalidate();
    });
    connect(remove, &QPushButton::clicked, this, [this] {
        if (table->currentRow() >= 0) {
            table->removeRow(table->currentRow());
            for (int row = 0; row < table->rowCount(); ++row)
                table->item(row, 0)->setText(processName(row));
            invalidate();
        }
    });
    connect(algorithm, &QComboBox::currentIndexChanged, this, [this] {
        updateAlgorithm();
        invalidate();
    });
    connect(quantum, &QSpinBox::valueChanged, this, [this] { invalidate(); });
    connect(play, &QPushButton::clicked, this, [this] {
        if (playing) {
            playing = false;
            animation.stop();
            nextSliceTimer.stop();
        } else {
            if (position >= slices.size())
                rewind();
            playing = true;
            if (animation.state() != QAbstractAnimation::Running)
                advance();
        }
        updateButtons();
    });
    connect(step, &QPushButton::clicked, this, [this] {
        playing = false;
        animation.stop();
        nextSliceTimer.stop();
        if (animation.state() != QAbstractAnimation::Running)
            advance();
        updateButtons();
    });
    connect(restart, &QPushButton::clicked, this, [this] {
        if (!slices.empty())
            rewind();
    });
    connect(themeToggle, &QPushButton::toggled, this,
            [this](bool enabled) { applyStyle(enabled); });

    applyStyle(false);
    updateAlgorithm();
    updateButtons();
    chart->setSlices(slices);
    chart->resizeFor(scroll->viewport()->width());
}

bool ModernInterface::eventFilter(QObject *object, QEvent *event)
{
    if (scroll && chart && object == scroll->viewport() && event->type() == QEvent::Resize) {
        chart->resizeFor(static_cast<QResizeEvent *>(event)->size().width());
    }
    return QWidget::eventFilter(object, event);
}

std::vector<ModernInterface::ProcessInput> ModernInterface::processInputs() const
{
    std::vector<ProcessInput> inputs;
    inputs.reserve(table->rowCount());
    for (int row = 0; row < table->rowCount(); ++row) {
        auto valueAt = [this, row](int column) -> int {
            auto *spin = qobject_cast<QSpinBox *>(table->cellWidget(row, column));
            return spin ? spin->value() : 0;
        };
        inputs.push_back({valueAt(1), valueAt(2), valueAt(3)});
    }
    return inputs;
}

void ModernInterface::setProcessInputs(const std::vector<ProcessInput> &inputs)
{
    table->setRowCount(0);
    for (const ProcessInput &input : inputs)
        addProcess(input.arrival, input.burst, input.priority);
    invalidate();
}

int ModernInterface::selectedAlgorithm() const
{
    return algorithm->currentIndex();
}

int ModernInterface::selectedQuantum() const
{
    return quantum->value();
}

bool ModernInterface::isDarkMode() const
{
    return darkMode;
}

void ModernInterface::setSchedulingOptions(int algorithmIndex, int quantumValue)
{
    {
        const QSignalBlocker blockAlgorithm(algorithm);
        const QSignalBlocker blockQuantum(quantum);
        algorithm->setCurrentIndex(std::clamp(algorithmIndex, 0, 4));
        quantum->setValue(std::clamp(quantumValue, quantum->minimum(), quantum->maximum()));
    }
    updateAlgorithm();
    invalidate();
}

void ModernInterface::runCurrentSchedule()
{
    calculate();
}

void ModernInterface::addProcess(int arrival, int burst, int priority)
{
    const int row = table->rowCount();
    table->insertRow(row);
    auto *name = new QTableWidgetItem(processName(row));
    name->setTextAlignment(Qt::AlignCenter);
    name->setFlags(name->flags() & ~Qt::ItemIsEditable);
    table->setItem(row, 0, name);

    const int values[] = {arrival, burst, priority};
    for (int i = 0; i < 3; ++i) {
        auto *value = new QSpinBox;
        if (i == 1)
            value->setRange(1, 1000);
        else if (i == 2)
            value->setRange(std::numeric_limits<int>::min(),
                            std::numeric_limits<int>::max());
        else
            value->setRange(0, 1000);
        value->setValue(values[i]);
        value->setAlignment(Qt::AlignCenter);
        value->setFrame(false);
        value->setAccessibleName(table->horizontalHeaderItem(i + 1)->text()
                                 + " " + name->text());
        table->setCellWidget(row, i + 1, value);
        connect(value, &QSpinBox::valueChanged, this, [this] { invalidate(); });
    }
    table->setColumnHidden(3, algorithm->currentIndex() != 3);
}

void ModernInterface::loadExample()
{
    table->setRowCount(0);
    addProcess(0, 24, 3);
    addProcess(0, 3, 1);
    addProcess(0, 3, 2);
    invalidate();
}

void ModernInterface::updateAlgorithm()
{
    const int index = algorithm->currentIndex();
    quantum->setVisible(index == 4);
    quantumLabel->setVisible(index == 4);
    table->setColumnHidden(3, index != 3);

    const QString notes[] = {
        "First Come, First Served",
        "Shortest Job First (non-preemptive)",
        "Shortest Remaining Time First (preemptive)",
        "Lower number runs first (non-preemptive)",
        "Each process gets up to one quantum"
    };
    hint->setText(notes[index]);
}

void ModernInterface::invalidate()
{
    playing = false;
    animation.stop();
    nextSliceTimer.stop();
    position = 0;
    slices.clear();
    chart->setSlices(slices);
    chart->resizeFor(scroll->viewport()->width());
    chart->reveal(0);
    scroll->horizontalScrollBar()->setValue(0);
    status->setText("Ready");
    waiting->setText("Avg Waiting  <b>--</b>");
    turnaround->setText("Avg Turnaround  <b>--</b>");
    results->setRowCount(0);
    updateButtons();
}

void ModernInterface::calculate()
{
    const int count = table->rowCount();
    if (count == 0) {
        QMessageBox::information(this, "Processes needed", "Add at least one process.");
        return;
    }

    std::vector<Process> inputs;
    inputs.reserve(count);
    for (int row = 0; row < count; ++row) {
        auto valueAt = [this, row](int column) -> int {
            auto *spin = qobject_cast<QSpinBox *>(table->cellWidget(row, column));
            return spin ? spin->value() : 0;
        };
        const int arrival = valueAt(1);
        const int burst = valueAt(2);
        const int priority = valueAt(3);
        if (arrival < 0 || arrival > 1000 || burst < 1 || burst > 1000) {
            QMessageBox::warning(this, "Invalid input",
                                 QString("Check the values in process P%1.").arg(row + 1));
            return;
        }
        inputs.push_back(makeProcess(row + 1, arrival, burst, priority));
    }

    const int types[] = {FCFS, SJF, SRTF, PRIORITY, RR};
    const int selectedType = types[algorithm->currentIndex()];
    const std::vector<int> timeline = simulate(inputs, selectedType, quantum->value());

    double averageWaiting = 0;
    double averageTurnaround = 0;
    const std::vector<GanttBlock> blocks = makeGantt(timeline);
    calcResults(inputs, averageWaiting, averageTurnaround);

    slices.clear();
    slices.reserve(blocks.size());
    for (const auto &block : blocks) {
        slices.push_back({block.processId < 0 ? -1 : block.processId - 1,
                          block.start, block.end});
    }

    chart->setSlices(slices);
    chart->resizeFor(scroll->viewport()->width());
    rewind();

    waiting->setText(QString("Avg Waiting  <b>%1</b>")
                     .arg(averageWaiting, 0, 'f', 2));
    turnaround->setText(QString("Avg Turnaround  <b>%1</b>")
                         .arg(averageTurnaround, 0, 'f', 2));

    results->setRowCount(count);
    for (int row = 0; row < count; ++row) {
        const Process &process = inputs[row];
        const QString values[] = {
            processName(row), QString::number(process.finish),
            QString::number(process.waiting), QString::number(process.turnaround)
        };
        for (int column = 0; column < 4; ++column) {
            auto *cell = new QTableWidgetItem(values[column]);
            cell->setTextAlignment(Qt::AlignCenter);
            results->setItem(row, column, cell);
        }
    }

    playing = true;
    advance();
    updateButtons();
}

void ModernInterface::advance()
{
    if (position >= slices.size())
        return;

    const double from = position;
    {
        const QSignalBlocker block(&animation);
        animation.setStartValue(from);
        animation.setEndValue(std::floor(from) + 1.0);
    }
    animation.start();
}

void ModernInterface::rewind()
{
    playing = false;
    animation.stop();
    nextSliceTimer.stop();
    position = 0;
    chart->reveal(0);
    scroll->horizontalScrollBar()->setValue(0);
    status->setText(QString("Step 0 / %1").arg(int(slices.size())));
    updateButtons();
}

void ModernInterface::updateButtons()
{
    play->setEnabled(!slices.empty());
    play->setText(playing ? "Pause" : "Play");
    step->setEnabled(position < slices.size());
}

void ModernInterface::applyStyle(bool enabled)
{
    darkMode = enabled;
    QString style = QStringLiteral(R"(
        QWidget { font-family: "Segoe UI"; font-size: 13px; color: @ink; }
        QWidget#window { background: @canvas; }
        QLabel#title { font-size: 29px; font-weight: 750; }
        QLabel#heading { font-size: 16px; font-weight: 750; }
        QLabel#muted { color: @muted; }
        QFrame#inputCard, QFrame#outputCard {
            background: @surface; border: 1px solid @line; border-radius: 14px;
        }
        QScrollArea, QScrollArea QWidget, QMessageBox { background: @surface; }
        QTableWidget {
            background: @surface; alternate-background-color: @canvas;
            gridline-color: @line; border: 1px solid @line;
            selection-background-color: @hover; selection-color: @ink;
        }
        QHeaderView::section {
            background: @soft; color: @ink; padding: 9px; font-weight: 700;
            border: 0; border-bottom: 1px solid @line;
        }
        QSpinBox, QComboBox {
            background: @surface; border: 1px solid @line;
            border-radius: 8px; min-height: 22px; padding: 7px 10px;
            selection-background-color: @accent; selection-color: @onAccent;
        }
        QComboBox QAbstractItemView {
            background: @surface; color: @ink; border: 1px solid @line;
            selection-background-color: @hover; selection-color: @ink;
        }
        QSpinBox:focus, QComboBox:focus, QPushButton:focus { border-color: @accent; }
        QTableWidget QSpinBox { background: transparent; border: 0; }
        QPushButton {
            background: @soft; border: 1px solid @line;
            border-radius: 8px; padding: 7px 11px; min-height: 21px; font-weight: 600;
        }
        QPushButton:hover, QPushButton:checked { background: @hover; }
        QPushButton#primary { background: @accent; color: @onAccent; border-color: @accent; }
        QPushButton#primary:hover { background: @strong; }
        QPushButton:disabled {
            background: @canvas; color: @muted; border-color: @line;
        }
        QLabel#metric {
            background: @surface; border: 1px solid @line;
            border-radius: 8px; padding: 8px 11px;
        }
    )");

    const char *colors[][3] = {
        {"@canvas", "#f2f5ef", "#101a19"}, {"@surface", "#ffffff", "#182625"},
        {"@ink", "#182e28", "#edf6ee"}, {"@muted", "#546962", "#a9bdb5"},
        {"@line", "#dce6df", "#314541"}, {"@soft", "#eaf4ec", "#223b34"},
        {"@hover", "#dbeee0", "#2a4a40"}, {"@accent", "#176443", "#a9e3ad"},
        {"@strong", "#104d33", "#c2efc4"}, {"@onAccent", "#ffffff", "#153326"}
    };
    for (const auto &color : colors)
        style.replace(QLatin1String(color[0]),
                      QLatin1String(color[enabled ? 2 : 1]));

    QPalette palette;
    palette.setColor(QPalette::ButtonText, QColor(enabled ? "#edf6ee" : "#182e28"));
    palette.setColor(QPalette::Text, palette.color(QPalette::ButtonText));
    palette.setColor(QPalette::WindowText, palette.color(QPalette::ButtonText));
    palette.setColor(QPalette::Base, QColor(enabled ? "#182625" : "#ffffff"));
    palette.setColor(QPalette::Window, QColor(enabled ? "#101a19" : "#f2f5ef"));
    palette.setColor(QPalette::Button, QColor(enabled ? "#223b34" : "#eaf4ec"));
    setPalette(palette);
    setStyleSheet(style);
    themeToggle->setText(enabled ? "Light mode" : "Dark mode");
    chart->setDarkMode(enabled);
    emit themeChanged(enabled);
}
