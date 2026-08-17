#pragma once

#include <QObject>
#include <QString>
#include <cstddef>
#include "camerasettings.h"
#include "camerathread.h"

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavdevice/avdevice.h>
#include <libswscale/swscale.h>
}

class CameraManager : public QObject
{
    Q_OBJECT

public:
    explicit CameraManager(QObject *parent = nullptr);
    ~CameraManager();
    
    bool initialize(const CameraSettings &settings);
    void cleanup();
    
    CameraThread* getThread() const { return cameraThread; }
    AVFormatContext* getFormatContext() const { return formatCtx; }
    AVCodecContext* getCodecContext() const { return codecCtx; }
    SwsContext* getSwsContext() const { return swsCtx; }
    int getVideoStreamIndex() const { return videoStreamIndex; }
    
    const CameraSettings& getSettings() const { return settings; }
    void setSettings(const CameraSettings &newSettings) { settings = newSettings; }

signals:
    void errorOccurred(const QString &message);
    void warningOccurred(const QString &message);

private:
    bool openCamera();
    bool tryOpenCameraWithFallback(int width, int height, int fps);
    void applyCameraOptions(AVDictionary **options, int widthOverride = -1, int heightOverride = -1, int fpsOverride = -1);
    bool findVideoStream();
    bool initializeCodec();
    bool initializeSwsContext();
    
    CameraSettings settings;
    AVFormatContext *formatCtx;
    AVCodecContext *codecCtx;
    SwsContext *swsCtx;
    int videoStreamIndex;
    CameraThread *cameraThread;
};