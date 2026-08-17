#pragma once

#include <QString>
#include <Qt>

extern "C" {
#include <libavformat/avformat.h>
}

struct CameraSettings {
    QString deviceName;
    int width;
    int height;
    int framerate;
    int swsFlags;
    Qt::TransformationMode displayTransform;
    int rtbufsize;
    bool lowDelay;
    int threadCount;
    AVPixelFormat inputPixelFormat;
    
    CameraSettings() 
        : deviceName("HP Wide Vision HD Camera")
        , width(640)
        , height(480)
        , framerate(30)
        , swsFlags(0)
        , displayTransform(Qt::FastTransformation)
        , rtbufsize(50000)
        , lowDelay(true)
        , threadCount(1)
        , inputPixelFormat(AV_PIX_FMT_YUV420P)
    {}
};

struct ResolutionPreset {
    int width;
    int height;
    const char* label;
};

struct FallbackOption {
    int width;
    int height;
    int fps;
};