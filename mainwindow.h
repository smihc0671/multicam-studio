#pragma once

#include "cameraconfig.h"

#include <QElapsedTimer>
#include <QImage>
#include <QMainWindow>
#include <QTimer>

#include <array>
#include <memory>

#include <opencv2/videoio.hpp>

class CameraSettingsDialog;
class CameraStream;
class QCheckBox;
class QCloseEvent;
class QComboBox;
class QLabel;
class QPushButton;
class QString;
class VideoWidget;
class QWidget;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    static constexpr int CameraCount = 4;

    void initializeConfigs();
    void buildUi();
    void rebuildStreams();

    void startCamera(int cameraIndex);
    void stopCamera(int cameraIndex);
    void stopAllCameras();
    void openSettings();

    void connectStreamSignals(int cameraIndex);

    void updateState(
        int cameraIndex,
        const QString &text,
        const QString &color
    );

    void updateButtons(int cameraIndex);
    void updatePanelTexts();

    void changeCameraAtPosition(
        int position,
        int selectedCameraIndex
    );

    int positionOfCamera(int cameraIndex) const;
    int cameraAtPosition(int position) const;

    void chooseRecordingDirectory();
    bool ensureRecordingDirectory();

    void startRecordingSession();
    void pauseOrResumeRecording();
    void stopRecordingSession();
    void updateRecordingUi();
    void updateRecordingClock();

    QString recordingBaseName() const;
    QString individualRecordingPath(
        int cameraIndex,
        const QString &baseName
    ) const;
    QString panoramaRecordingPath(
        const QString &baseName
    ) const;

    bool startSelectedIndividualRecordings(
        const QString &baseName
    );

    bool startPanoramaRecording(
        const QString &baseName
    );

    void stopPanoramaRecording();
    void writePanoramaFrame();
    cv::Mat buildPanoramaFrame() const;

    qint64 recordingElapsedMilliseconds() const;
    int selectedDurationMilliseconds() const;

    void centerOnScreen();

private:
    std::array<int, CameraCount> m_displayOrder{
        2, 0, 1, 3
    };

    std::array<CameraConfig, CameraCount> m_configs{};
    std::array<std::unique_ptr<CameraStream>, CameraCount> m_streams;

    std::array<QWidget *, CameraCount> m_panoramaPanels{};
    std::array<VideoWidget *, CameraCount> m_videoWidgets{};
    std::array<QLabel *, CameraCount> m_titleLabels{};
    std::array<QLabel *, CameraCount> m_stateLabels{};
    std::array<QComboBox *, CameraCount> m_orderBoxes{};
    std::array<QPushButton *, CameraCount> m_startButtons{};
    std::array<QPushButton *, CameraCount> m_stopButtons{};
    std::array<QCheckBox *, CameraCount> m_recordChecks{};

    std::array<QImage, CameraCount> m_latestFrames{};
    std::array<bool, CameraCount> m_individualRecordingActive{};

    QPushButton *m_settingsButton = nullptr;
    QPushButton *m_stopAllButton = nullptr;
    QLabel *m_statusLabel = nullptr;

    QComboBox *m_durationBox = nullptr;
    QCheckBox *m_panoramaRecordCheck = nullptr;
    QPushButton *m_chooseFolderButton = nullptr;
    QLabel *m_recordingFolderLabel = nullptr;
    QPushButton *m_startRecordingButton = nullptr;
    QPushButton *m_pauseRecordingButton = nullptr;
    QPushButton *m_stopRecordingButton = nullptr;
    QLabel *m_recordingTimeLabel = nullptr;

    QTimer m_recordingUiTimer;
    QTimer m_panoramaWriteTimer;
    QElapsedTimer m_recordingSegmentTimer;

    qint64 m_recordingAccumulatedMilliseconds = 0;
    QString m_recordingDirectory;
    QString m_activeRecordingBaseName;

    cv::VideoWriter m_panoramaWriter;

    bool m_recordingSessionActive = false;
    bool m_recordingSessionPaused = false;
    bool m_panoramaRecordingActive = false;
};
