#pragma once

#include <QThread>
#include <QImage>
#include <QString>
#include <atomic>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libavutil/time.h>
#include <libswscale/swscale.h>
}

class CameraThread : public QThread
{
    Q_OBJECT

public:
    CameraThread(AVFormatContext *formatCtx, AVCodecContext *codecCtx, 
                 SwsContext *swsCtx, int videoStreamIndex, QObject *parent = nullptr);
    ~CameraThread();
    
    void stop();

signals:
    void frameReady(const QImage &image);
    void errorOccurred(const QString &message);

protected:
    void run() override;

private:
    AVFormatContext *m_formatCtx;
    AVCodecContext *m_codecCtx;
    SwsContext *m_swsCtx;
    int m_videoStreamIndex;
    std::atomic<bool> m_running;
    
    AVFrame *m_frame;
    AVFrame *m_rgbFrame;
    uint8_t *m_buffer;
};