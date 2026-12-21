#pragma once

#include "cameraconfig.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QImage>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>

class VideoWidget;

class CameraStream final : public QObject
{
    Q_OBJECT

public:
    explicit CameraStream(
        const CameraConfig &config,
        VideoWidget *videoWidget,
        QObject *parent = nullptr
    );

    ~CameraStream() override;

    CameraConfig config() const;

    bool isRunning() const;
    bool isRecording() const;
    bool isRecordingPaused() const;
    bool isPaused() const;

    /*
     * Mevcut canlı akışı yeniden açmadan, ekrana gönderilen döndürülmüş
     * görüntüyü MJPG kodlamalı AVI dosyasına kaydeder.
     */
    bool startRecording(const QString &filePath);
    void pauseRecording();
    void resumeRecording();
    void stopRecording();

    qint64 recordingElapsedMilliseconds() const;

    int rotationDegrees() const;
    void setRotationDegrees(int degrees);

public slots:
    bool start();
    void stop();

    /* VideoFile kaynakları için oynatma kontrolü. */
    void pause();
    void resume();

signals:
    void stateChanged(bool running);
    void recordingChanged(bool recording);
    void recordingPausedChanged(bool paused);

    /*
     * MainWindow panoramik kayıt oluştururken her kameranın son işlenmiş
     * karesini bu sinyalden alır. Görüntü RGB888 formatındadır ve tarih/saat
     * yazısı kareye işlenmiştir.
     */
    void frameReady(int cameraIndex, const QImage &frame);

    void statusMessage(const QString &message);
    void errorOccurred(const QString &message);

private slots:
    void readCameraData();
    void readCameraError();

    void processFinished(
        int exitCode,
        QProcess::ExitStatus exitStatus
    );

    void processErrorOccurred(
        QProcess::ProcessError error
    );

    void readVideoFileFrame();

private:
    bool startV4L2();
    bool startVideoFile();

    void stopV4L2();
    void stopVideoFile();

    void processAvailableFrames();
    void processOneRawFrame(const char *frameData);

    cv::Mat decodeCameraFrame(const char *frameData) const;
    cv::Mat rotateFrame(const cv::Mat &frame) const;
    cv::Mat cropPanoramaFrame(const cv::Mat &frame) const;

    void processDisplayFrame(const cv::Mat &sourceBgr);
    void drawTimestamp(cv::Mat &bgrFrame) const;
    void writeRecordingFrame(const cv::Mat &bgrFrame);
    void displayRgbFrame(const cv::Mat &rgbFrame);

    QStringList buildV4l2Arguments() const;
    void resetCaptureBuffer();
    int calculatePlaybackInterval() const;
    double configuredFps() const;

private:
    CameraConfig m_config;
    VideoWidget *m_videoWidget = nullptr;

    QProcess *m_captureProcess = nullptr;
    QByteArray m_captureBuffer;
    qsizetype m_frameSizeBytes = 0;

    QTimer *m_playbackTimer = nullptr;
    cv::VideoCapture m_videoCapture;

    cv::VideoWriter m_videoWriter;
    QString m_recordingFilePath;

    QElapsedTimer m_recordingSegmentTimer;
    qint64 m_recordingAccumulatedMilliseconds = 0;

    bool m_running = false;
    bool m_stopping = false;
    bool m_paused = false;
    bool m_recording = false;
    bool m_recordingPaused = false;
};
