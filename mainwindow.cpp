#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QVBoxLayout>
#include <QMessageBox>
#include <QInputDialog>
#include <QLineEdit>
#include <QDebug>
#include <QDialog>
#include <QFormLayout>
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QGroupBox>
#include <QDialogButtonBox>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QLabel>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , cameraManager(nullptr)
{
    ui->setupUi(this);
    setWindowTitle("Camera Viewer");
    resize(800, 600);
    
    setupMenuBar();
    setupUI();
    initDefaultSettings();
    
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAttribute(Qt::WA_NoSystemBackground);
    
    initCamera();
}

MainWindow::~MainWindow()
{
    if (cameraManager) {
        cameraManager->cleanup();
    }
    delete ui;
}

void MainWindow::setupMenuBar()
{
    QMenuBar *menuBar = new QMenuBar(this);
    QMenu *settingsMenu = menuBar->addMenu("Settings");
    QAction *settingsAction = settingsMenu->addAction("Quality Settings...");
    connect(settingsAction, &QAction::triggered, this, &MainWindow::openSettings);
    this->setMenuBar(menuBar);
}

void MainWindow::setupUI()
{
    videoLabel = new QLabel(this);
    videoLabel->setAlignment(Qt::AlignCenter);
    videoLabel->setMinimumSize(640, 480);
    videoLabel->setScaledContents(false);
    
    QWidget *centralWidget = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(centralWidget);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(videoLabel);
    setCentralWidget(centralWidget);
}

void MainWindow::initDefaultSettings()
{
    settings.deviceName = "HP Wide Vision HD Camera";
    settings.width = 640;
    settings.height = 480;
    settings.framerate = 30;
    settings.swsFlags = SWS_FAST_BILINEAR;
    settings.displayTransform = Qt::FastTransformation;
    settings.rtbufsize = 50000;
    settings.lowDelay = true;
    settings.threadCount = 1;
    settings.inputPixelFormat = AV_PIX_FMT_YUV420P;
}

void MainWindow::initCamera()
{
    if (cameraManager) {
        cameraManager->cleanup();
        delete cameraManager;
        cameraManager = nullptr;
    }
    
    cameraManager = new CameraManager(this);
    
    connect(cameraManager, &CameraManager::errorOccurred, this, [this](const QString &message) {
        QMessageBox::critical(this, "Error", message);
    });
    
    connect(cameraManager, &CameraManager::warningOccurred, this, [this](const QString &message) {
        QMessageBox::warning(this, "Warning", message);
    });
    
    if (!cameraManager->initialize(settings)) {
        return;
    }
    
    connect(cameraManager->getThread(), &CameraThread::frameReady, 
            this, &MainWindow::onFrameReady, Qt::QueuedConnection);
    
    connect(cameraManager->getThread(), &CameraThread::errorOccurred,
            this, [this](const QString &message) {
        QMessageBox::critical(this, "Camera Thread Error", message);
    });
    
    cameraManager->getThread()->start();
    
    resize(cameraManager->getCodecContext()->width + 20, 
           cameraManager->getCodecContext()->height + 80);
}

void MainWindow::applySettings()
{
    initCamera();
}

void MainWindow::openSettings()
{
    showSettingsDialog();
}

void MainWindow::onFrameReady(const QImage &image)
{
    QPixmap pixmap = QPixmap::fromImage(image);
    if (pixmap.size() != videoLabel->size()) {
        pixmap = pixmap.scaled(videoLabel->size(), Qt::KeepAspectRatio, settings.displayTransform);
    }
    videoLabel->setPixmap(pixmap);
}

void MainWindow::showSettingsDialog()
{
    QDialog dialog(this);
    dialog.setWindowTitle("Camera Quality Settings");
    dialog.setMinimumWidth(500);
    
    QVBoxLayout *mainLayout = new QVBoxLayout(&dialog);
    
    QGroupBox *infoGroup = createInfoGroupBox(&dialog);
    QGroupBox *resolutionGroup = createResolutionGroupBox(&dialog);
    QGroupBox *framerateGroup = createFramerateGroupBox(&dialog);
    QGroupBox *swsGroup = createScalingGroupBox(&dialog);
    QGroupBox *displayGroup = createDisplayGroupBox(&dialog);
    QGroupBox *bufferGroup = createBufferGroupBox(&dialog);
    QGroupBox *presetGroup = createPresetGroupBox(&dialog);
    
    mainLayout->addWidget(infoGroup);
    mainLayout->addWidget(presetGroup);
    mainLayout->addWidget(resolutionGroup);
    mainLayout->addWidget(framerateGroup);
    mainLayout->addWidget(swsGroup);
    mainLayout->addWidget(displayGroup);
    mainLayout->addWidget(bufferGroup);
    
    QDialogButtonBox *buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    
    QComboBox *resolutionCombo = resolutionGroup->findChild<QComboBox*>();
    QComboBox *framerateCombo = framerateGroup->findChild<QComboBox*>();
    QComboBox *swsCombo = swsGroup->findChild<QComboBox*>();
    QComboBox *displayCombo = displayGroup->findChild<QComboBox*>();
    QComboBox *bufferCombo = bufferGroup->findChild<QComboBox*>();
    QCheckBox *lowDelayCheck = bufferGroup->findChild<QCheckBox*>();
    QSpinBox *threadSpin = bufferGroup->findChild<QSpinBox*>();
    QComboBox *presetCombo = presetGroup->findChild<QComboBox*>();
    
    connect(presetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            &dialog, [&](int index) {
        applyPresetToDialog(index, resolutionCombo, framerateCombo, swsCombo,
                          displayCombo, bufferCombo, lowDelayCheck, threadSpin);
    });
    connect(buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    
    mainLayout->addWidget(buttonBox);
    
    if (dialog.exec() == QDialog::Accepted) {
        readSettingsFromDialog(dialog, resolutionCombo, framerateCombo, swsCombo,
                             displayCombo, bufferCombo, lowDelayCheck, threadSpin);
        applySettings();
    }
}

QGroupBox* MainWindow::createInfoGroupBox(QDialog *parent)
{
    QGroupBox *infoGroup = new QGroupBox("Camera Info (摄像头信息)", parent);
    QFormLayout *infoLayout = new QFormLayout(infoGroup);
    
    QLabel *cameraNameLabel = new QLabel(settings.deviceName, parent);
    QLabel *supportedResLabel = new QLabel(
        "HP Wide Vision HD Camera 通常支持:\n"
        "• 640x480 @ 30fps (基本)\n"
        "• 1280x720 @ 30fps (HD)\n"
        "• 1920x1080 @ 30fps (Full HD)\n\n"
        "如果不支持高分辨率，请检查摄像头驱动是否最新。", parent);
    supportedResLabel->setWordWrap(true);
    supportedResLabel->setStyleSheet("color: gray; font-size: 10px;");
    
    infoLayout->addRow("摄像头:", cameraNameLabel);
    infoLayout->addRow("支持分辨率:", supportedResLabel);
    
    return infoGroup;
}

QGroupBox* MainWindow::createResolutionGroupBox(QDialog *parent)
{
    QGroupBox *resolutionGroup = new QGroupBox("Resolution (画质核心参数)", parent);
    QFormLayout *resolutionLayout = new QFormLayout(resolutionGroup);
    
    QComboBox *resolutionCombo = new QComboBox(parent);
    resolutionCombo->addItem("320x240 (QVGA) - 最低画质，最低延迟");
    resolutionCombo->addItem("640x480 (VGA) - 标准画质，低延迟");
    resolutionCombo->addItem("800x600 (SVGA) - 较好画质");
    resolutionCombo->addItem("1280x720 (HD) - 高清画质，中等延迟");
    resolutionCombo->addItem("1920x1080 (Full HD) - 最高画质，较高延迟");
    
    int resIndex = 1;
    if (settings.width == 320) resIndex = 0;
    else if (settings.width == 640) resIndex = 1;
    else if (settings.width == 800) resIndex = 2;
    else if (settings.width == 1280) resIndex = 3;
    else if (settings.width == 1920) resIndex = 4;
    resolutionCombo->setCurrentIndex(resIndex);
    
    QLabel *resolutionDesc = new QLabel("分辨率越高画质越好，但会增加CPU/GPU负载和延迟\n"
                                        "高分辨率需要摄像头硬件支持", parent);
    resolutionDesc->setWordWrap(true);
    resolutionDesc->setStyleSheet("color: gray; font-size: 10px;");
    
    resolutionLayout->addRow("分辨率:", resolutionCombo);
    resolutionLayout->addRow("说明:", resolutionDesc);
    
    return resolutionGroup;
}

QGroupBox* MainWindow::createFramerateGroupBox(QDialog *parent)
{
    QGroupBox *framerateGroup = new QGroupBox("Frame Rate (流畅度)", parent);
    QFormLayout *framerateLayout = new QFormLayout(framerateGroup);
    
    QComboBox *framerateCombo = new QComboBox(parent);
    framerateCombo->addItem("15 FPS - 低流畅度，最低延迟");
    framerateCombo->addItem("24 FPS - 电影感流畅度");
    framerateCombo->addItem("30 FPS - 标准流畅度");
    framerateCombo->addItem("60 FPS - 最高流畅度，高延迟");
    
    int fpsIndex = 2;
    if (settings.framerate == 15) fpsIndex = 0;
    else if (settings.framerate == 24) fpsIndex = 1;
    else if (settings.framerate == 30) fpsIndex = 2;
    else if (settings.framerate == 60) fpsIndex = 3;
    framerateCombo->setCurrentIndex(fpsIndex);
    
    QLabel *framerateDesc = new QLabel("帧率越高画面越流畅，但会增加延迟和CPU使用率\n"
                                       "高帧率需要摄像头硬件支持", parent);
    framerateDesc->setWordWrap(true);
    framerateDesc->setStyleSheet("color: gray; font-size: 10px;");
    
    framerateLayout->addRow("帧率:", framerateCombo);
    framerateLayout->addRow("说明:", framerateDesc);
    
    return framerateGroup;
}

QGroupBox* MainWindow::createScalingGroupBox(QDialog *parent)
{
    QGroupBox *swsGroup = new QGroupBox("Scaling Algorithm (缩放算法)", parent);
    QFormLayout *swsLayout = new QFormLayout(swsGroup);
    
    QComboBox *swsCombo = new QComboBox(parent);
    swsCombo->addItem("Fast Bilinear - 快速双线性，最快但画质最差");
    swsCombo->addItem("Bilinear - 双线性插值，速度与画质平衡");
    swsCombo->addItem("Bicubic - 双三次插值，画质好，速度较慢");
    swsCombo->addItem("Lanczos - Lanczos算法，最佳画质，最慢");
    
    int swsIndex = 0;
    if (settings.swsFlags == SWS_FAST_BILINEAR) swsIndex = 0;
    else if (settings.swsFlags == SWS_BILINEAR) swsIndex = 1;
    else if (settings.swsFlags == SWS_BICUBIC) swsIndex = 2;
    else if (settings.swsFlags == SWS_LANCZOS) swsIndex = 3;
    swsCombo->setCurrentIndex(swsIndex);
    
    QLabel *swsDesc = new QLabel("缩放算法用于将YUV转换为RGB显示\n"
                                 "高质量算法在窗口缩放时效果更明显", parent);
    swsDesc->setWordWrap(true);
    swsDesc->setStyleSheet("color: gray; font-size: 10px;");
    
    swsLayout->addRow("算法:", swsCombo);
    swsLayout->addRow("说明:", swsDesc);
    
    return swsGroup;
}

QGroupBox* MainWindow::createDisplayGroupBox(QDialog *parent)
{
    QGroupBox *displayGroup = new QGroupBox("Display Rendering (显示渲染)", parent);
    QFormLayout *displayLayout = new QFormLayout(displayGroup);
    
    QComboBox *displayCombo = new QComboBox(parent);
    displayCombo->addItem("Fast - 快速缩放，适合低延迟");
    displayCombo->addItem("Smooth - 平滑缩放，画质更好");
    
    displayCombo->setCurrentIndex(settings.displayTransform == Qt::FastTransformation ? 0 : 1);
    
    QLabel *displayDesc = new QLabel("Qt显示时的图像缩放质量\n"
                                     "Smooth模式在窗口大小变化时画质更好", parent);
    displayDesc->setWordWrap(true);
    displayDesc->setStyleSheet("color: gray; font-size: 10px;");
    
    displayLayout->addRow("渲染模式:", displayCombo);
    displayLayout->addRow("说明:", displayDesc);
    
    return displayGroup;
}

QGroupBox* MainWindow::createBufferGroupBox(QDialog *parent)
{
    QGroupBox *bufferGroup = new QGroupBox("Buffer & Delay (缓冲与延迟)", parent);
    QFormLayout *bufferLayout = new QFormLayout(bufferGroup);
    
    QComboBox *bufferCombo = new QComboBox(parent);
    bufferCombo->addItem("Ultra Low (25KB) - 最低延迟，可能丢帧");
    bufferCombo->addItem("Low (50KB) - 低延迟，轻微丢帧风险");
    bufferCombo->addItem("Medium (100KB) - 平衡延迟和稳定性");
    bufferCombo->addItem("High (500KB) - 高稳定性，较高延迟");
    
    int bufIndex = 1;
    if (settings.rtbufsize <= 25000) bufIndex = 0;
    else if (settings.rtbufsize <= 50000) bufIndex = 1;
    else if (settings.rtbufsize <= 100000) bufIndex = 2;
    else bufIndex = 3;
    bufferCombo->setCurrentIndex(bufIndex);
    
    QCheckBox *lowDelayCheck = new QCheckBox("启用低延迟模式 (禁用B帧和内部缓冲)", parent);
    lowDelayCheck->setChecked(settings.lowDelay);
    
    QSpinBox *threadSpin = new QSpinBox(parent);
    threadSpin->setRange(1, 8);
    threadSpin->setValue(settings.threadCount);
    
    QLabel *bufferDesc = new QLabel("缓冲区越小延迟越低，但可能丢帧\n"
                                    "单线程解码延迟更低，多线程适合高分辨率", parent);
    bufferDesc->setWordWrap(true);
    bufferDesc->setStyleSheet("color: gray; font-size: 10px;");
    
    bufferLayout->addRow("缓冲区大小:", bufferCombo);
    bufferLayout->addRow("低延迟模式:", lowDelayCheck);
    bufferLayout->addRow("解码线程数:", threadSpin);
    bufferLayout->addRow("说明:", bufferDesc);
    
    return bufferGroup;
}

QGroupBox* MainWindow::createPresetGroupBox(QDialog *parent)
{
    QGroupBox *presetGroup = new QGroupBox("Quick Presets (快速预设)", parent);
    QFormLayout *presetLayout = new QFormLayout(presetGroup);
    
    QComboBox *presetCombo = new QComboBox(parent);
    presetCombo->addItem("Low Latency - 最低延迟优先");
    presetCombo->addItem("Balanced - 延迟与画质平衡");
    presetCombo->addItem("High Quality - 最高画质优先");
    presetCombo->addItem("Custom - 自定义");
    presetCombo->setCurrentIndex(0);
    
    QLabel *presetDesc = new QLabel("选择预设会自动配置所有参数，之后可手动微调", parent);
    presetDesc->setWordWrap(true);
    presetDesc->setStyleSheet("color: gray; font-size: 10px;");
    
    presetLayout->addRow("预设:", presetCombo);
    presetLayout->addRow("说明:", presetDesc);
    
    return presetGroup;
}

void MainWindow::applyPresetToDialog(int presetIndex, QComboBox *resolutionCombo, QComboBox *framerateCombo,
                                    QComboBox *swsCombo, QComboBox *displayCombo, QComboBox *bufferCombo,
                                    QCheckBox *lowDelayCheck, QSpinBox *threadSpin)
{
    if (presetIndex == 0) {
        resolutionCombo->setCurrentIndex(1);
        framerateCombo->setCurrentIndex(2);
        swsCombo->setCurrentIndex(0);
        displayCombo->setCurrentIndex(0);
        bufferCombo->setCurrentIndex(0);
        lowDelayCheck->setChecked(true);
        threadSpin->setValue(1);
    } else if (presetIndex == 1) {
        resolutionCombo->setCurrentIndex(2);
        framerateCombo->setCurrentIndex(2);
        swsCombo->setCurrentIndex(1);
        displayCombo->setCurrentIndex(0);
        bufferCombo->setCurrentIndex(2);
        lowDelayCheck->setChecked(true);
        threadSpin->setValue(1);
    } else if (presetIndex == 2) {
        resolutionCombo->setCurrentIndex(4);
        framerateCombo->setCurrentIndex(3);
        swsCombo->setCurrentIndex(3);
        displayCombo->setCurrentIndex(1);
        bufferCombo->setCurrentIndex(3);
        lowDelayCheck->setChecked(false);
        threadSpin->setValue(4);
    }
}

void MainWindow::readSettingsFromDialog(QDialog &dialog, QComboBox *resolutionCombo, QComboBox *framerateCombo,
                                       QComboBox *swsCombo, QComboBox *displayCombo, QComboBox *bufferCombo,
                                       QCheckBox *lowDelayCheck, QSpinBox *threadSpin)
{
    switch (resolutionCombo->currentIndex()) {
        case 0: settings.width = 320; settings.height = 240; break;
        case 1: settings.width = 640; settings.height = 480; break;
        case 2: settings.width = 800; settings.height = 600; break;
        case 3: settings.width = 1280; settings.height = 720; break;
        case 4: settings.width = 1920; settings.height = 1080; break;
    }
    
    switch (framerateCombo->currentIndex()) {
        case 0: settings.framerate = 15; break;
        case 1: settings.framerate = 24; break;
        case 2: settings.framerate = 30; break;
        case 3: settings.framerate = 60; break;
    }
    
    switch (swsCombo->currentIndex()) {
        case 0: settings.swsFlags = SWS_FAST_BILINEAR; break;
        case 1: settings.swsFlags = SWS_BILINEAR; break;
        case 2: settings.swsFlags = SWS_BICUBIC; break;
        case 3: settings.swsFlags = SWS_LANCZOS; break;
    }
    
    settings.displayTransform = displayCombo->currentIndex() == 0 ? Qt::FastTransformation : Qt::SmoothTransformation;
    
    switch (bufferCombo->currentIndex()) {
        case 0: settings.rtbufsize = 25000; break;
        case 1: settings.rtbufsize = 50000; break;
        case 2: settings.rtbufsize = 100000; break;
        case 3: settings.rtbufsize = 500000; break;
    }
    
    settings.lowDelay = lowDelayCheck->isChecked();
    settings.threadCount = threadSpin->value();
}