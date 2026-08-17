#pragma once

#include <QMainWindow>
#include <QImage>
#include <QLabel>
#include <QStringList>
#include "camerasettings.h"
#include "cameramanager.h"

QT_BEGIN_NAMESPACE
namespace Ui {
    class MainWindow;
}
class QVBoxLayout;
class QDialog;
class QGroupBox;
class QComboBox;
class QCheckBox;
class QSpinBox;
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onFrameReady(const QImage &image);
    void openSettings();

private:
    Ui::MainWindow *ui;
    QLabel *videoLabel;
    
    CameraManager *cameraManager;
    CameraSettings settings;
    
    void setupMenuBar();
    void setupUI();
    void initDefaultSettings();
    void initCamera();
    void applySettings();
    void showSettingsDialog();
    
    QGroupBox* createInfoGroupBox(QDialog *parent);
    QGroupBox* createResolutionGroupBox(QDialog *parent);
    QGroupBox* createFramerateGroupBox(QDialog *parent);
    QGroupBox* createScalingGroupBox(QDialog *parent);
    QGroupBox* createDisplayGroupBox(QDialog *parent);
    QGroupBox* createBufferGroupBox(QDialog *parent);
    QGroupBox* createPresetGroupBox(QDialog *parent);
    
    void applyPresetToDialog(int presetIndex, QComboBox *resolutionCombo, QComboBox *framerateCombo,
                            QComboBox *swsCombo, QComboBox *displayCombo, QComboBox *bufferCombo,
                            QCheckBox *lowDelayCheck, QSpinBox *threadSpin);
    void readSettingsFromDialog(QDialog &dialog, QComboBox *resolutionCombo, QComboBox *framerateCombo,
                               QComboBox *swsCombo, QComboBox *displayCombo, QComboBox *bufferCombo,
                               QCheckBox *lowDelayCheck, QSpinBox *threadSpin);
};