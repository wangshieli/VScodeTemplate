#include "camerathread.h"
#include <QImage>

CameraThread::CameraThread(AVFormatContext *formatCtx, AVCodecContext *codecCtx, 
                           SwsContext *swsCtx, int videoStreamIndex, QObject *parent)
    : QThread(parent)
    , m_formatCtx(formatCtx)
    , m_codecCtx(codecCtx)
    , m_swsCtx(swsCtx)
    , m_videoStreamIndex(videoStreamIndex)
    , m_running(true)
    , m_frame(nullptr)
    , m_rgbFrame(nullptr)
    , m_buffer(nullptr)
{
    setPriority(QThread::TimeCriticalPriority);
    
    m_frame = av_frame_alloc();
    m_rgbFrame = av_frame_alloc();
    
    if (!m_frame || !m_rgbFrame) {
        emit errorOccurred("Failed to allocate video frames");
        return;
    }
    
    if (!m_codecCtx) {
        emit errorOccurred("Invalid codec context");
        return;
    }
    
    int numBytes = av_image_get_buffer_size(AV_PIX_FMT_RGB24, codecCtx->width, codecCtx->height, 1);
    if (numBytes <= 0) {
        emit errorOccurred("Failed to calculate image buffer size");
        return;
    }
    
    m_buffer = (uint8_t *)av_malloc(numBytes);
    if (!m_buffer) {
        emit errorOccurred("Failed to allocate image buffer");
        return;
    }
    
    av_image_fill_arrays(m_rgbFrame->data, m_rgbFrame->linesize, m_buffer, 
                         AV_PIX_FMT_RGB24, codecCtx->width, codecCtx->height, 1);
}

CameraThread::~CameraThread()
{
    stop();
    wait();
    
    av_frame_free(&m_frame);
    av_frame_free(&m_rgbFrame);
    av_free(m_buffer);
}

void CameraThread::stop()
{
    m_running = false;
}

void CameraThread::run()
{
    if (!m_frame || !m_rgbFrame || !m_buffer) {
        return;
    }
    
    if (!m_formatCtx || !m_codecCtx || !m_swsCtx) {
        return;
    }
    
    AVPacket *packet = av_packet_alloc();
    if (!packet) {
        emit errorOccurred("Failed to allocate packet");
        return;
    }
    
    while (m_running) {
        int ret = av_read_frame(m_formatCtx, packet);
        if (ret < 0) {
            if (!m_running) {
                break;
            }
            av_usleep(1000);
            continue;
        }
        
        if (packet->stream_index == m_videoStreamIndex) {
            ret = avcodec_send_packet(m_codecCtx, packet);
            if (ret < 0 && ret != AVERROR(EAGAIN)) {
                av_packet_unref(packet);
                continue;
            }
            
            while (ret >= 0 || ret == AVERROR(EAGAIN)) {
                ret = avcodec_receive_frame(m_codecCtx, m_frame);
                if (ret == 0) {
                    sws_scale(m_swsCtx, m_frame->data, m_frame->linesize, 0, 
                             m_codecCtx->height, m_rgbFrame->data, m_rgbFrame->linesize);
                    
                    QImage image(m_rgbFrame->data[0], m_codecCtx->width, m_codecCtx->height, 
                                m_rgbFrame->linesize[0], QImage::Format_RGB888);
                    
                    emit frameReady(image.copy());
                } else if (ret == AVERROR(EAGAIN)) {
                    break;
                } else {
                    break;
                }
            }
        }
        
        av_packet_unref(packet);
    }
    
    av_packet_free(&packet);
}