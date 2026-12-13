#pragma once

#include <QWidget>
#include <QVariantAnimation>
#include <QTimer>
#include <vector>

class QComboBox;
class QLabel;
class QPushButton;
class QScrollArea;
class QSpinBox;
class QTableWidget;
class ModernChart;

class ModernInterface : public QWidget
{
    Q_OBJECT

public:
    struct ChartSlice {
        int process; // zero-based process index; -1 means idle
        int start;
        int end;
    };
    struct ProcessInput {
        int arrival;
        int burst;
        int priority;
    };

    explicit ModernInterface(QWidget *parent = nullptr);

    std::vector<ProcessInput> processInputs() const;
    void setProcessInputs(const std::vector<ProcessInput> &inputs);
    int selectedAlgorithm() const;
    int selectedQuantum() const;
    void setSchedulingOptions(int algorithmIndex, int quantumValue);
    void runCurrentSchedule();
    bool isDarkMode() const;

signals:
    void themeChanged(bool dark);

protected:
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    void addProcess(int arrival, int burst, int priority);
    void loadExample();
    void updateAlgorithm();
    void invalidate();
    void calculate();
    void advance();
    void rewind();
    void updateButtons();
    void applyStyle(bool darkMode);

    QTableWidget *table = nullptr;
    QTableWidget *results = nullptr;
    QComboBox *algorithm = nullptr;
    QSpinBox *quantum = nullptr;
    QLabel *quantumLabel = nullptr;
    QLabel *hint = nullptr;
    QLabel *status = nullptr;
    QLabel *waiting = nullptr;
    QLabel *turnaround = nullptr;
    QPushButton *play = nullptr;
    QPushButton *step = nullptr;
    QPushButton *themeToggle = nullptr;
    QScrollArea *scroll = nullptr;
    ModernChart *chart = nullptr;

    QVariantAnimation animation;
    QTimer nextSliceTimer;
    std::vector<ChartSlice> slices;
    double position = 0;
    bool playing = false;
    bool darkMode = false;
};
