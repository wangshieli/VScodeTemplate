#include "cameramanager.h"
#include <QMessageBox>
#include <QWidget>

CameraManager::CameraManager(QObject *parent)
    : QObject(parent)
    , formatCtx(nullptr)
    , codecCtx(nullptr)
    , swsCtx(nullptr)
    , videoStreamIndex(-1)
    , cameraThread(nullptr)
{
}

CameraManager::~CameraManager()
{
    cleanup();
}

void CameraManager::applyCameraOptions(AVDictionary **options, int widthOverride, int heightOverride, int fpsOverride)
{
    int w = widthOverride >= 0 ? widthOverride : settings.width;
    int h = heightOverride >= 0 ? heightOverride : settings.height;
    int fps = fpsOverride >= 0 ? fpsOverride : settings.framerate;
    
    QString resStr = QString("%1x%2").arg(w).arg(h);
    av_dict_set(options, "video_size", resStr.toUtf8().constData(), 0);
    av_dict_set(options, "framerate", QString::number(fps).toUtf8().constData(), 0);
    av_dict_set(options, "rtbufsize", QString::number(settings.rtbufsize).toUtf8().constData(), 0);
    
    if (settings.lowDelay) {
        av_dict_set(options, "fflags", "nobuffer+flush_packets", 0);
        av_dict_set(options, "flags", "low_delay", 0);
    }
    av_dict_set(options, "probesize", "32", 0);
    av_dict_set(options, "max_analyze_duration", "0", 0);
}

bool CameraManager::tryOpenCameraWithFallback(int width, int height, int fps)
{
    const AVInputFormat *inputFmt = av_find_input_format("dshow");
    if (!inputFmt) {
        return false;
    }
    
    AVDictionary *options = nullptr;
    applyCameraOptions(&options, width, height, fps);
    
    QString devicePath = "video=" + settings.deviceName;
    int ret = avformat_open_input(&formatCtx, devicePath.toUtf8().constData(), inputFmt, &options);
    
    av_dict_free(&options);
    
    return ret >= 0;
}

bool CameraManager::openCamera()
{
    avdevice_register_all();
    
    const AVInputFormat *inputFmt = av_find_input_format("dshow");
    if (!inputFmt) {
        emit errorOccurred("Failed to find dshow input format");
        return false;
    }
    
    AVDictionary *options = nullptr;
    applyCameraOptions(&options);
    
    QString devicePath = "video=" + settings.deviceName;
    int ret = avformat_open_input(&formatCtx, devicePath.toUtf8().constData(), inputFmt, &options);
    
    if (ret >= 0) {
        av_dict_free(&options);
        return true;
    }
    
    av_dict_free(&options);
    
    FallbackOption fallbacks[] = {
        {1280, 720, 30},
        {800, 600, 30},
        {640, 480, 30},
        {640, 480, 15}
    };
    
    const int fallbackCount = static_cast<int>(sizeof(fallbacks) / sizeof(fallbacks[0]));
    int origWidth = settings.width;
    int origHeight = settings.height;
    int origFps = settings.framerate;
    
    for (int i = 0; i < fallbackCount; i++) {
        if (origWidth == fallbacks[i].width && origHeight == fallbacks[i].height && 
            origFps == fallbacks[i].fps) {
            continue;
        }
        
        if (tryOpenCameraWithFallback(fallbacks[i].width, fallbacks[i].height, fallbacks[i].fps)) {
            settings.width = fallbacks[i].width;
            settings.height = fallbacks[i].height;
            settings.framerate = fallbacks[i].fps;
            
            emit warningOccurred(
                QString("摄像头不支持 %1x%2@%3fps\n"
                        "已自动回退到 %4x%5@%6fps")
                    .arg(origWidth).arg(origHeight).arg(origFps)
                    .arg(settings.width).arg(settings.height).arg(settings.framerate));
            return true;
        }
    }
    
    char errbuf[128];
    av_strerror(ret, errbuf, sizeof(errbuf));
    emit errorOccurred(
        QString("Failed to open camera: %1\n\n"
                "Device: %2\n\n"
                "Tip: Your camera may not support the requested resolution/framerate.\n"
                "Try 640x480@30fps which is universally supported.")
            .arg(errbuf).arg(devicePath));
    return false;
}

bool CameraManager::findVideoStream()
{
    if (!formatCtx) {
        emit errorOccurred("No format context available");
        return false;
    }
    
    int ret = avformat_find_stream_info(formatCtx, nullptr);
    if (ret < 0) {
        emit errorOccurred("Failed to find stream info");
        return false;
    }
    
    videoStreamIndex = -1;
    for (unsigned int i = 0; i < formatCtx->nb_streams; i++) {
        if (formatCtx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            videoStreamIndex = i;
            break;
        }
    }
    
    if (videoStreamIndex == -1) {
        emit errorOccurred("No video stream found");
        return false;
    }
    
    return true;
}

bool CameraManager::initializeCodec()
{
    if (!formatCtx || videoStreamIndex < 0) {
        emit errorOccurred("No valid video stream");
        return false;
    }
    
    AVCodecParameters *codecParams = formatCtx->streams[videoStreamIndex]->codecpar;
    const AVCodec *codec = avcodec_find_decoder(codecParams->codec_id);
    if (!codec) {
        emit errorOccurred("Unsupported codec");
        return false;
    }
    
    codecCtx = avcodec_alloc_context3(codec);
    if (!codecCtx) {
        emit errorOccurred("Failed to allocate codec context");
        return false;
    }
    
    avcodec_parameters_to_context(codecCtx, codecParams);
    
    if (settings.lowDelay) {
        codecCtx->flags |= AV_CODEC_FLAG_LOW_DELAY;
        codecCtx->flags2 |= AV_CODEC_FLAG2_FAST;
    }
    codecCtx->thread_count = settings.threadCount;
    
    int ret = avcodec_open2(codecCtx, codec, nullptr);
    if (ret < 0) {
        emit errorOccurred("Failed to open codec");
        return false;
    }
    
    return true;
}

bool CameraManager::initializeSwsContext()
{
    if (!codecCtx) {
        emit errorOccurred("No codec context available");
        return false;
    }
    
    swsCtx = sws_getContext(
        codecCtx->width, codecCtx->height, codecCtx->pix_fmt,
        codecCtx->width, codecCtx->height, AV_PIX_FMT_RGB24,
        settings.swsFlags, nullptr, nullptr, nullptr
    );
    
    if (!swsCtx) {
        emit errorOccurred("Failed to initialize swscale context");
        return false;
    }
    
    return true;
}

bool CameraManager::initialize(const CameraSettings &newSettings)
{
    cleanup();
    
    settings = newSettings;
    
    if (!openCamera()) {
        return false;
    }
    
    if (!findVideoStream()) {
        cleanup();
        return false;
    }
    
    if (!initializeCodec()) {
        cleanup();
        return false;
    }
    
    if (!initializeSwsContext()) {
        cleanup();
        return false;
    }
    
    cameraThread = new CameraThread(formatCtx, codecCtx, swsCtx, videoStreamIndex);
    
    return true;
}

void CameraManager::cleanup()
{
    if (cameraThread) {
        cameraThread->stop();
        cameraThread->wait(2000);
        delete cameraThread;
        cameraThread = nullptr;
    }
    
    if (codecCtx) {
        avcodec_free_context(&codecCtx);
        codecCtx = nullptr;
    }
    if (formatCtx) {
        avformat_close_input(&formatCtx);
        formatCtx = nullptr;
    }
    if (swsCtx) {
        sws_freeContext(swsCtx);
        swsCtx = nullptr;
    }
    
    videoStreamIndex = -1;
}