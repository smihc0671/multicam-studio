#include "camerastream.h"
#include "videowidget.h"

#include <QDateTime>
#include <QFileInfo>

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

CameraStream::CameraStream(
    const CameraConfig &config,
    VideoWidget *videoWidget,
    QObject *parent)
    : QObject(parent),
      m_config(config),
      m_videoWidget(videoWidget)
{
    m_frameSizeBytes =
        static_cast<qsizetype>(m_config.width) *
        static_cast<qsizetype>(m_config.height) *
        2;

    m_captureProcess = new QProcess(this);
    m_captureProcess->setProcessChannelMode(QProcess::SeparateChannels);

    connect(
        m_captureProcess,
        &QProcess::readyReadStandardOutput,
        this,
        &CameraStream::readCameraData
    );

    connect(
        m_captureProcess,
        &QProcess::readyReadStandardError,
        this,
        &CameraStream::readCameraError
    );

    connect(
        m_captureProcess,
        qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
        this,
        &CameraStream::processFinished
    );

    connect(
        m_captureProcess,
        &QProcess::errorOccurred,
        this,
        &CameraStream::processErrorOccurred
    );

    m_playbackTimer = new QTimer(this);
    m_playbackTimer->setTimerType(Qt::PreciseTimer);

    connect(
        m_playbackTimer,
        &QTimer::timeout,
        this,
        &CameraStream::readVideoFileFrame
    );
}

CameraStream::~CameraStream()
{
    stop();
}

CameraConfig CameraStream::config() const
{
    return m_config;
}

bool CameraStream::isRunning() const
{
    return m_running;
}

bool CameraStream::isRecording() const
{
    return m_recording;
}

bool CameraStream::isRecordingPaused() const
{
    return m_recording && m_recordingPaused;
}

bool CameraStream::isPaused() const
{
    return m_paused;
}

double CameraStream::configuredFps() const
{
    const double fps =
        static_cast<double>(m_config.fpsNumerator) /
        std::max(1, m_config.fpsDenominator);

    if (!std::isfinite(fps) || fps < 1.0 || fps > 240.0)
        return 31.0;

    return fps;
}

bool CameraStream::start()
{
    if (m_running)
        return true;

    if (!m_videoWidget)
    {
        emit errorOccurred(
            QStringLiteral("%1 için görüntü alanı bulunamadı.")
                .arg(m_config.displayName)
        );
        return false;
    }

    switch (m_config.sourceType)
    {
    case CameraSourceType::V4L2Device:
        return startV4L2();

    case CameraSourceType::VideoFile:
        return startVideoFile();

    case CameraSourceType::TestPattern:
    default:
        emit errorOccurred(
            QStringLiteral("%1 için desteklenmeyen kaynak türü.")
                .arg(m_config.displayName)
        );
        return false;
    }
}

bool CameraStream::startV4L2()
{
    if (!m_captureProcess)
        return false;

    if (m_captureProcess->state() != QProcess::NotRunning)
    {
        m_captureProcess->kill();
        m_captureProcess->waitForFinished(1000);
    }

    resetCaptureBuffer();

    const QString format = m_config.pixelFormat.trimmed().toUpper();

    if (format != QStringLiteral("UYVY") &&
        format != QStringLiteral("UYVY8_2X8") &&
        format != QStringLiteral("YUYV") &&
        format != QStringLiteral("YUY2") &&
        format != QStringLiteral("NV16"))
    {
        emit errorOccurred(
            QStringLiteral("%1 için desteklenmeyen piksel formatı: %2. "
                           "Desteklenenler: UYVY, YUYV ve NV16.")
                .arg(m_config.displayName, m_config.pixelFormat)
        );
        return false;
    }

    /* UYVY, YUYV ve NV16 biçimlerinde kare başına 2 byte/piksel vardır. */
    m_frameSizeBytes =
        static_cast<qsizetype>(m_config.width) *
        static_cast<qsizetype>(m_config.height) *
        2;

    if (m_config.width <= 0 ||
        m_config.height <= 0 ||
        m_frameSizeBytes <= 0)
    {
        emit errorOccurred(QStringLiteral("Geçersiz kamera çözünürlüğü."));
        return false;
    }

    m_stopping = false;

    const QString program = QStringLiteral("v4l2-ctl");
    const QStringList arguments = buildV4l2Arguments();

    m_captureProcess->start(program, arguments);

    if (!m_captureProcess->waitForStarted(3000))
    {
        emit errorOccurred(
            QStringLiteral("%1 başlatılamadı: %2")
                .arg(m_config.displayName, m_captureProcess->errorString())
        );
        return false;
    }

    m_running = true;
    emit stateChanged(true);
    emit statusMessage(
        QStringLiteral("%1 canlı akışı başladı.")
            .arg(m_config.displayName)
    );

    return true;
}

bool CameraStream::startVideoFile()
{
    if (m_config.videoFilePath.isEmpty() ||
        !QFileInfo::exists(m_config.videoFilePath))
    {
        emit errorOccurred(QStringLiteral("Video dosyası bulunamadı."));
        return false;
    }

    m_videoCapture.release();

    if (!m_videoCapture.open(m_config.videoFilePath.toStdString()))
    {
        emit errorOccurred(QStringLiteral("Video dosyası açılamadı."));
        return false;
    }

    m_running = true;
    m_paused = false;
    m_playbackTimer->start(calculatePlaybackInterval());

    emit stateChanged(true);
    return true;
}

void CameraStream::stop()
{
    m_stopping = true;
    stopRecording();

    if (m_config.sourceType == CameraSourceType::V4L2Device)
        stopV4L2();
    else if (m_config.sourceType == CameraSourceType::VideoFile)
        stopVideoFile();

    const bool wasRunning = m_running;
    m_running = false;
    m_paused = false;

    if (m_videoWidget)
        m_videoWidget->clearFrame();

    if (wasRunning)
        emit stateChanged(false);

    m_stopping = false;
}

void CameraStream::stopV4L2()
{
    if (!m_captureProcess)
        return;

    if (m_captureProcess->state() != QProcess::NotRunning)
    {
        m_captureProcess->terminate();

        if (!m_captureProcess->waitForFinished(1000))
        {
            m_captureProcess->kill();
            m_captureProcess->waitForFinished(1000);
        }
    }

    resetCaptureBuffer();
}

void CameraStream::stopVideoFile()
{
    if (m_playbackTimer)
        m_playbackTimer->stop();

    m_videoCapture.release();
}

void CameraStream::pause()
{
    if (m_config.sourceType != CameraSourceType::VideoFile ||
        !m_running || m_paused)
    {
        return;
    }

    m_playbackTimer->stop();
    m_paused = true;
}

void CameraStream::resume()
{
    if (m_config.sourceType != CameraSourceType::VideoFile ||
        !m_running || !m_paused)
    {
        return;
    }

    m_playbackTimer->start(calculatePlaybackInterval());
    m_paused = false;
}

bool CameraStream::startRecording(const QString &filePath)
{
    if (!m_running || m_config.sourceType != CameraSourceType::V4L2Device)
    {
        emit errorOccurred(
            QStringLiteral("Kayıttan önce canlı kamera başlatılmalıdır.")
        );
        return false;
    }

    if (filePath.isEmpty())
        return false;

    if (m_recording)
        return true;

    const bool rotatedSideways =
        m_config.rotationDegrees == 90 ||
        m_config.rotationDegrees == 270;

    const cv::Size outputSize(
        rotatedSideways ? m_config.height : m_config.width,
        rotatedSideways ? m_config.width : m_config.height
    );

    const int fourcc = cv::VideoWriter::fourcc('M', 'J', 'P', 'G');

    if (!m_videoWriter.open(
            filePath.toStdString(),
            fourcc,
            configuredFps(),
            outputSize,
            true))
    {
        emit errorOccurred(
            QStringLiteral("AVI dosyası açılamadı: %1").arg(filePath)
        );
        return false;
    }

    m_recordingFilePath = filePath;
    m_recordingAccumulatedMilliseconds = 0;
    m_recordingSegmentTimer.restart();
    m_recordingPaused = false;
    m_recording = true;

    emit recordingChanged(true);
    emit recordingPausedChanged(false);
    emit statusMessage(
        QStringLiteral("Kayıt başladı: %1").arg(filePath)
    );

    return true;
}

void CameraStream::pauseRecording()
{
    if (!m_recording || m_recordingPaused)
        return;

    if (m_recordingSegmentTimer.isValid())
        m_recordingAccumulatedMilliseconds += m_recordingSegmentTimer.elapsed();

    m_recordingPaused = true;
    emit recordingPausedChanged(true);
}

void CameraStream::resumeRecording()
{
    if (!m_recording || !m_recordingPaused)
        return;

    m_recordingSegmentTimer.restart();
    m_recordingPaused = false;
    emit recordingPausedChanged(false);
}

void CameraStream::stopRecording()
{
    if (!m_recording)
        return;

    if (!m_recordingPaused && m_recordingSegmentTimer.isValid())
        m_recordingAccumulatedMilliseconds += m_recordingSegmentTimer.elapsed();

    m_recording = false;
    m_recordingPaused = false;

    if (m_videoWriter.isOpened())
        m_videoWriter.release();

    emit recordingPausedChanged(false);
    emit recordingChanged(false);
    emit statusMessage(
        QStringLiteral("Kayıt tamamlandı: %1")
            .arg(m_recordingFilePath)
    );
}

qint64 CameraStream::recordingElapsedMilliseconds() const
{
    if (!m_recording)
        return m_recordingAccumulatedMilliseconds;

    if (m_recordingPaused || !m_recordingSegmentTimer.isValid())
        return m_recordingAccumulatedMilliseconds;

    return m_recordingAccumulatedMilliseconds +
           m_recordingSegmentTimer.elapsed();
}

int CameraStream::rotationDegrees() const
{
    return m_config.rotationDegrees;
}

void CameraStream::setRotationDegrees(int degrees)
{
    switch (degrees)
    {
    case 0:
    case 90:
    case 180:
    case 270:
        m_config.rotationDegrees = degrees;
        break;
    default:
        m_config.rotationDegrees = 0;
        break;
    }
}

QStringList CameraStream::buildV4l2Arguments() const
{
    return {
        QStringLiteral("-d"),
        m_config.devicePath,
        QStringLiteral("--set-fmt-video=width=%1,height=%2,pixelformat=%3")
            .arg(m_config.width)
            .arg(m_config.height)
            .arg(m_config.pixelFormat),
        QStringLiteral("--set-parm=%1")
            .arg(QString::number(configuredFps(), 'f', 3)),
        QStringLiteral("--stream-mmap=4"),
        QStringLiteral("--stream-count=1000000000"),
        QStringLiteral("--stream-to=-")
    };
}

void CameraStream::readCameraData()
{
    if (!m_captureProcess)
        return;

    const QByteArray data = m_captureProcess->readAllStandardOutput();

    if (data.isEmpty())
        return;

    m_captureBuffer.append(data);
    processAvailableFrames();
}

void CameraStream::processAvailableFrames()
{
    if (m_frameSizeBytes <= 0)
        return;

    while (m_captureBuffer.size() >= m_frameSizeBytes)
    {
        processOneRawFrame(m_captureBuffer.constData());
        m_captureBuffer.remove(0, m_frameSizeBytes);
    }

    if (m_captureBuffer.size() > m_frameSizeBytes * 4)
        resetCaptureBuffer();
}

cv::Mat CameraStream::decodeCameraFrame(const char *frameData) const
{
    if (!frameData || m_config.width <= 0 || m_config.height <= 0)
        return {};

    const int width = m_config.width;
    const int height = m_config.height;
    const QString format = m_config.pixelFormat.trimmed().toUpper();

    cv::Mat bgr;

    if (format == QStringLiteral("UYVY") ||
        format == QStringLiteral("UYVY8_2X8"))
    {
        cv::Mat packed(
            height,
            width,
            CV_8UC2,
            const_cast<char *>(frameData)
        );

        cv::cvtColor(packed, bgr, cv::COLOR_YUV2BGR_UYVY);
        return bgr;
    }

    if (format == QStringLiteral("YUYV") ||
        format == QStringLiteral("YUY2"))
    {
        cv::Mat packed(
            height,
            width,
            CV_8UC2,
            const_cast<char *>(frameData)
        );

        cv::cvtColor(packed, bgr, cv::COLOR_YUV2BGR_YUY2);
        return bgr;
    }

    if (format == QStringLiteral("NV16"))
    {
        /*
         * NV16: önce tam çözünürlüklü Y düzlemi, ardından her satırda
         * yatay olarak 2 pikselde bir paylaşılan U/V çiftleri bulunur.
         * OpenCV 4.8'de doğrudan NV16 dönüşümü her derlemede bulunmadığı
         * için YUV444 ara görüntüsü oluşturularak güvenli biçimde çevrilir.
         */
        const auto *bytes = reinterpret_cast<const unsigned char *>(frameData);
        const unsigned char *yPlane = bytes;
        const unsigned char *uvPlane = bytes + width * height;

        cv::Mat yuv444(height, width, CV_8UC3);

        for (int row = 0; row < height; ++row)
        {
            const unsigned char *yRow = yPlane + row * width;
            const unsigned char *uvRow = uvPlane + row * width;
            cv::Vec3b *destination = yuv444.ptr<cv::Vec3b>(row);

            for (int column = 0; column < width; column += 2)
            {
                const unsigned char u = uvRow[column];
                const unsigned char v = uvRow[column + 1];

                destination[column] = cv::Vec3b(yRow[column], u, v);

                if (column + 1 < width)
                    destination[column + 1] =
                        cv::Vec3b(yRow[column + 1], u, v);
            }
        }

        cv::cvtColor(yuv444, bgr, cv::COLOR_YUV2BGR);
        return bgr;
    }

    return {};
}

void CameraStream::processOneRawFrame(const char *frameData)
{
    const cv::Mat bgr = decodeCameraFrame(frameData);

    if (!bgr.empty())
        processDisplayFrame(bgr);
}

void CameraStream::processDisplayFrame(const cv::Mat &sourceBgr)
{
    cv::Mat rotated = rotateFrame(sourceBgr);

    if (rotated.empty())
        return;

    cv::Mat output = rotated.clone();
    drawTimestamp(output);
    writeRecordingFrame(output);

    cv::Mat rgb;
    cv::cvtColor(output, rgb, cv::COLOR_BGR2RGB);
    displayRgbFrame(rgb);
}

void CameraStream::drawTimestamp(cv::Mat &bgrFrame) const
{
    if (bgrFrame.empty())
        return;

    const QString wallClock =
        QDateTime::currentDateTime().toString(
            QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")
        );

    QString text = wallClock;

    if (m_recording)
    {
        const qint64 totalSeconds =
            recordingElapsedMilliseconds() / 1000;

        const qint64 hours = totalSeconds / 3600;
        const qint64 minutes = (totalSeconds % 3600) / 60;
        const qint64 seconds = totalSeconds % 60;

        text += QStringLiteral("   REC %1%2:%3:%4")
                    .arg(m_recordingPaused
                             ? QStringLiteral("PAUSED ")
                             : QString())
                    .arg(hours, 2, 10, QLatin1Char('0'))
                    .arg(minutes, 2, 10, QLatin1Char('0'))
                    .arg(seconds, 2, 10, QLatin1Char('0'));
    }

    const std::string timestamp = text.toStdString();
    const double fontScale = std::max(0.42, bgrFrame.cols / 1300.0);
    const int thickness = std::max(1, static_cast<int>(std::round(fontScale * 2.0)));

    int baseline = 0;
    const cv::Size textSize = cv::getTextSize(
        timestamp,
        cv::FONT_HERSHEY_SIMPLEX,
        fontScale,
        thickness,
        &baseline
    );

    const int x = 8;
    const int y = std::max(textSize.height + 10, 24);

    cv::rectangle(
        bgrFrame,
        cv::Rect(
            3,
            3,
            std::min(bgrFrame.cols - 3, textSize.width + 14),
            std::min(bgrFrame.rows - 3, textSize.height + baseline + 14)
        ),
        cv::Scalar(0, 0, 0),
        cv::FILLED
    );

    cv::putText(
        bgrFrame,
        timestamp,
        cv::Point(x, y),
        cv::FONT_HERSHEY_SIMPLEX,
        fontScale,
        m_recording && !m_recordingPaused
            ? cv::Scalar(0, 0, 255)
            : cv::Scalar(255, 255, 255),
        thickness,
        cv::LINE_AA
    );
}

void CameraStream::writeRecordingFrame(const cv::Mat &bgrFrame)
{
    if (!m_recording || m_recordingPaused || !m_videoWriter.isOpened())
        return;

    if (bgrFrame.empty())
        return;

    m_videoWriter.write(bgrFrame);
}

void CameraStream::displayRgbFrame(const cv::Mat &rgbFrame)
{
    if (rgbFrame.empty() || !m_videoWidget)
        return;

    const QImage temporaryImage(
        rgbFrame.data,
        rgbFrame.cols,
        rgbFrame.rows,
        static_cast<int>(rgbFrame.step),
        QImage::Format_RGB888
    );

    const QImage independentImage = temporaryImage.copy();
    m_videoWidget->setFrame(independentImage);

    emit frameReady(m_config.cameraIndex, independentImage);
}

void CameraStream::readVideoFileFrame()
{
    if (m_paused || !m_running || !m_videoCapture.isOpened())
        return;

    cv::Mat frame;

    if (!m_videoCapture.read(frame) || frame.empty())
    {
        if (!m_config.loopVideo)
        {
            stop();
            return;
        }

        m_videoCapture.set(cv::CAP_PROP_POS_FRAMES, 0.0);

        if (!m_videoCapture.read(frame) || frame.empty())
            return;
    }

    const cv::Mat cropped = cropPanoramaFrame(frame);

    if (!cropped.empty())
        processDisplayFrame(cropped);
}

cv::Mat CameraStream::rotateFrame(const cv::Mat &frame) const
{
    if (frame.empty())
        return {};

    cv::Mat rotated;

    switch (m_config.rotationDegrees)
    {
    case 90:
        cv::rotate(frame, rotated, cv::ROTATE_90_CLOCKWISE);
        return rotated;
    case 180:
        cv::rotate(frame, rotated, cv::ROTATE_180);
        return rotated;
    case 270:
        cv::rotate(frame, rotated, cv::ROTATE_90_COUNTERCLOCKWISE);
        return rotated;
    default:
        return frame;
    }
}

cv::Mat CameraStream::cropPanoramaFrame(const cv::Mat &frame) const
{
    if (frame.empty())
        return {};

    const double start = std::clamp(m_config.cropStartRatio, 0.0, 1.0);
    const double width = std::clamp(m_config.cropWidthRatio, 0.01, 1.0);

    int x = static_cast<int>(std::round(frame.cols * start));
    x = std::clamp(x, 0, std::max(0, frame.cols - 1));

    int cropWidth = static_cast<int>(std::round(frame.cols * width));
    cropWidth = std::clamp(cropWidth, 1, frame.cols - x);

    return frame(cv::Rect(x, 0, cropWidth, frame.rows)).clone();
}

int CameraStream::calculatePlaybackInterval() const
{
    double fps = m_videoCapture.get(cv::CAP_PROP_FPS);

    if (!std::isfinite(fps) || fps < 1.0 || fps > 240.0)
        fps = 30.0;

    return std::max(1, static_cast<int>(std::round(1000.0 / fps)));
}

void CameraStream::readCameraError()
{
    if (!m_captureProcess)
        return;

    const QString text = QString::fromLocal8Bit(
        m_captureProcess->readAllStandardError()
    ).trimmed();

    if (text.isEmpty() || text.contains(QStringLiteral("fps"), Qt::CaseInsensitive))
        return;

    emit statusMessage(
        QStringLiteral("%1 V4L2: %2")
            .arg(m_config.displayName, text)
    );
}

void CameraStream::processFinished(
    int exitCode,
    QProcess::ExitStatus exitStatus)
{
    const bool wasRunning = m_running;
    m_running = false;
    resetCaptureBuffer();
    stopRecording();

    if (wasRunning)
        emit stateChanged(false);

    if (m_stopping)
        return;

    emit errorOccurred(
        QStringLiteral("%1 kamera işlemi sona erdi. Kod: %2, durum: %3")
            .arg(m_config.displayName)
            .arg(exitCode)
            .arg(exitStatus == QProcess::NormalExit
                     ? QStringLiteral("normal")
                     : QStringLiteral("çöktü"))
    );
}

void CameraStream::processErrorOccurred(QProcess::ProcessError error)
{
    if (m_stopping)
        return;

    emit errorOccurred(
        QStringLiteral("%1 kamera işlemi hatası (%2): %3")
            .arg(m_config.displayName)
            .arg(static_cast<int>(error))
            .arg(m_captureProcess
                     ? m_captureProcess->errorString()
                     : QString())
    );
}

void CameraStream::resetCaptureBuffer()
{
    m_captureBuffer.clear();

    if (m_frameSizeBytes > 0)
    {
        m_captureBuffer.reserve(
            static_cast<int>(
                std::min<qsizetype>(
                    m_frameSizeBytes * 2,
                    std::numeric_limits<int>::max()
                )
            )
        );
    }
}
