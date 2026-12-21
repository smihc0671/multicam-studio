#include "mainwindow.h"

#include "camerasettingsdialog.h"
#include "camerastream.h"
#include "videowidget.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QDialog>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QVBoxLayout>
#include <QWidget>

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <utility>
#include <vector>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("MultiCam Studio"));
    resize(1600, 860);
    setMinimumSize(1200, 650);

    QSettings settings(
        QStringLiteral("MultiCamStudio"),
        QStringLiteral("MultiCamStudio")
    );

    m_recordingDirectory = settings.value(
        QStringLiteral("recordingDirectory")
    ).toString();

    initializeConfigs();
    buildUi();
    rebuildStreams();
    centerOnScreen();

    m_recordingUiTimer.setInterval(200);
    connect(
        &m_recordingUiTimer,
        &QTimer::timeout,
        this,
        &MainWindow::updateRecordingClock
    );

    m_panoramaWriteTimer.setTimerType(Qt::PreciseTimer);
    connect(
        &m_panoramaWriteTimer,
        &QTimer::timeout,
        this,
        &MainWindow::writePanoramaFrame
    );

    updateRecordingUi();
}

MainWindow::~MainWindow()
{
    stopRecordingSession();
    stopAllCameras();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    stopRecordingSession();
    stopAllCameras();
    event->accept();
}

void MainWindow::initializeConfigs()
{
    for (int i = 0; i < CameraCount; ++i)
    {
        CameraConfig config;
        config.cameraIndex = i;
        config.devicePath = QStringLiteral("/dev/video%1").arg(i);
        config.displayName =
            QStringLiteral("Kamera %1 — %2")
                .arg(i + 1)
                .arg(config.devicePath);
        config.pixelFormat = QStringLiteral("UYVY");
        config.width = 616;
        config.height = 512;
        config.fpsNumerator = 31;
        config.fpsDenominator = 1;
        config.rotationDegrees = 270;
        m_configs[i] = config;
    }
}

void MainWindow::buildUi()
{
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(8);

    auto *top = new QHBoxLayout();

    auto *title = new QLabel(
        QStringLiteral("PANORAMİK CANLI GÖRÜNTÜ"),
        central
    );
    title->setStyleSheet(
        QStringLiteral("font-size:18px;font-weight:700;")
    );

    m_settingsButton = new QPushButton(
        QStringLiteral("Kamera Ayarları"),
        central
    );

    m_stopAllButton = new QPushButton(
        QStringLiteral("Tümünü Durdur"),
        central
    );

    m_statusLabel = new QLabel(
        QStringLiteral(
            "Başlangıç sırası: Kamera 3, Kamera 1, Kamera 2, Kamera 4"
        ),
        central
    );
    m_statusLabel->setStyleSheet(
        QStringLiteral("font-weight:600;color:#00796b;")
    );

    top->addWidget(title);
    top->addWidget(m_settingsButton);
    top->addWidget(m_stopAllButton);
    top->addWidget(m_statusLabel, 1);
    root->addLayout(top);

    auto *recordingRow = new QHBoxLayout();

    recordingRow->addWidget(new QLabel(
        QStringLiteral("Kayıt süresi:"),
        central
    ));

    m_durationBox = new QComboBox(central);
    m_durationBox->addItem(QStringLiteral("1 dakika"), 1);
    m_durationBox->addItem(QStringLiteral("3 dakika"), 3);
    m_durationBox->addItem(QStringLiteral("5 dakika"), 5);

    m_panoramaRecordCheck = new QCheckBox(
        QStringLiteral("4 kamerayı panoramik kaydet"),
        central
    );
    m_panoramaRecordCheck->setChecked(true);

    m_chooseFolderButton = new QPushButton(
        QStringLiteral("Kayıt Klasörü"),
        central
    );

    m_recordingFolderLabel = new QLabel(central);
    m_recordingFolderLabel->setTextInteractionFlags(
        Qt::TextSelectableByMouse
    );

    m_startRecordingButton = new QPushButton(
        QStringLiteral("Kaydı Başlat"),
        central
    );

    m_pauseRecordingButton = new QPushButton(
        QStringLiteral("Kaydı Duraklat"),
        central
    );

    m_stopRecordingButton = new QPushButton(
        QStringLiteral("Kaydı Bitir"),
        central
    );

    m_recordingTimeLabel = new QLabel(
        QStringLiteral("REC 00:00:00"),
        central
    );
    m_recordingTimeLabel->setStyleSheet(
        QStringLiteral("font-weight:700;color:#666;padding:4px;")
    );

    recordingRow->addWidget(m_durationBox);
    recordingRow->addWidget(m_panoramaRecordCheck);
    recordingRow->addWidget(m_chooseFolderButton);
    recordingRow->addWidget(m_recordingFolderLabel, 1);
    recordingRow->addWidget(m_startRecordingButton);
    recordingRow->addWidget(m_pauseRecordingButton);
    recordingRow->addWidget(m_stopRecordingButton);
    recordingRow->addWidget(m_recordingTimeLabel);

    root->addLayout(recordingRow);

    auto *panorama = new QHBoxLayout();
    panorama->setContentsMargins(0, 0, 0, 0);
    panorama->setSpacing(0);

    for (int position = 0; position < CameraCount; ++position)
    {
        auto *panel = new QWidget(central);
        m_panoramaPanels[position] = panel;
        panel->setSizePolicy(
            QSizePolicy::Expanding,
            QSizePolicy::Expanding
        );

        auto *layout = new QVBoxLayout(panel);
        layout->setContentsMargins(1, 1, 1, 1);
        layout->setSpacing(2);

        auto *selectionRow = new QHBoxLayout();
        auto *positionLabel = new QLabel(
            QStringLiteral("Konum %1:").arg(position + 1),
            panel
        );

        m_orderBoxes[position] = new QComboBox(panel);

        for (int cameraIndex = 0;
             cameraIndex < CameraCount;
             ++cameraIndex)
        {
            m_orderBoxes[position]->addItem(
                QStringLiteral("Kamera %1 — /dev/video%2")
                    .arg(cameraIndex + 1)
                    .arg(cameraIndex),
                cameraIndex
            );
        }

        m_orderBoxes[position]->setCurrentIndex(
            m_orderBoxes[position]->findData(
                m_displayOrder[position]
            )
        );

        m_recordChecks[position] = new QCheckBox(
            QStringLiteral("Ayrı AVI kaydet"),
            panel
        );

        selectionRow->addWidget(positionLabel);
        selectionRow->addWidget(m_orderBoxes[position], 1);
        selectionRow->addWidget(m_recordChecks[position]);

        m_titleLabels[position] = new QLabel(panel);
        m_titleLabels[position]->setAlignment(Qt::AlignCenter);
        m_titleLabels[position]->setStyleSheet(
            QStringLiteral(
                "font-weight:700;background:#222;color:white;padding:5px;"
            )
        );

        m_videoWidgets[position] = new VideoWidget(panel);

        m_stateLabels[position] = new QLabel(
            QStringLiteral("HAZIR"),
            panel
        );
        m_stateLabels[position]->setAlignment(Qt::AlignCenter);

        auto *buttons = new QHBoxLayout();
        m_startButtons[position] = new QPushButton(
            QStringLiteral("Başlat"),
            panel
        );
        m_stopButtons[position] = new QPushButton(
            QStringLiteral("Durdur"),
            panel
        );

        buttons->addWidget(m_startButtons[position]);
        buttons->addWidget(m_stopButtons[position]);

        layout->addLayout(selectionRow);
        layout->addWidget(m_titleLabels[position]);
        layout->addWidget(m_videoWidgets[position], 1);
        layout->addWidget(m_stateLabels[position]);
        layout->addLayout(buttons);
        panorama->addWidget(panel, 1);

        connect(
            m_orderBoxes[position],
            qOverload<int>(&QComboBox::currentIndexChanged),
            this,
            [this, position](int)
            {
                changeCameraAtPosition(
                    position,
                    m_orderBoxes[position]->currentData().toInt()
                );
            }
        );

        connect(
            m_startButtons[position],
            &QPushButton::clicked,
            this,
            [this, position]()
            {
                startCamera(cameraAtPosition(position));
            }
        );

        connect(
            m_stopButtons[position],
            &QPushButton::clicked,
            this,
            [this, position]()
            {
                stopCamera(cameraAtPosition(position));
            }
        );
    }

    root->addLayout(panorama, 1);
    setCentralWidget(central);

    connect(
        m_settingsButton,
        &QPushButton::clicked,
        this,
        &MainWindow::openSettings
    );

    connect(
        m_stopAllButton,
        &QPushButton::clicked,
        this,
        &MainWindow::stopAllCameras
    );

    connect(
        m_chooseFolderButton,
        &QPushButton::clicked,
        this,
        &MainWindow::chooseRecordingDirectory
    );

    connect(
        m_startRecordingButton,
        &QPushButton::clicked,
        this,
        &MainWindow::startRecordingSession
    );

    connect(
        m_pauseRecordingButton,
        &QPushButton::clicked,
        this,
        &MainWindow::pauseOrResumeRecording
    );

    connect(
        m_stopRecordingButton,
        &QPushButton::clicked,
        this,
        &MainWindow::stopRecordingSession
    );

    updatePanelTexts();
}

void MainWindow::rebuildStreams()
{
    if (m_recordingSessionActive)
        stopRecordingSession();

    stopAllCameras();

    for (auto &stream : m_streams)
        stream.reset();

    m_latestFrames.fill(QImage());

    for (int cameraIndex = 0;
         cameraIndex < CameraCount;
         ++cameraIndex)
    {
        const int position = positionOfCamera(cameraIndex);

        if (position < 0)
            continue;

        if (!QFile::exists(m_configs[cameraIndex].devicePath))
        {
            updateState(
                cameraIndex,
                QStringLiteral("AYGIT YOK"),
                QStringLiteral("red")
            );
            updateButtons(cameraIndex);
            continue;
        }

        m_streams[cameraIndex] =
            std::make_unique<CameraStream>(
                m_configs[cameraIndex],
                m_videoWidgets[position],
                this
            );

        connectStreamSignals(cameraIndex);

        updateState(
            cameraIndex,
            QStringLiteral("HAZIR"),
            QStringLiteral("#666")
        );
        updateButtons(cameraIndex);
    }

    updatePanelTexts();
}

void MainWindow::startCamera(int cameraIndex)
{
    if (cameraIndex < 0 || cameraIndex >= CameraCount)
        return;

    if (!m_streams[cameraIndex])
    {
        updateState(
            cameraIndex,
            QStringLiteral("AYGIT YOK"),
            QStringLiteral("red")
        );
        return;
    }

    if (!m_streams[cameraIndex]->isRunning())
    {
        updateState(
            cameraIndex,
            QStringLiteral("BAŞLATILIYOR"),
            QStringLiteral("#c47f00")
        );

        if (!m_streams[cameraIndex]->start())
        {
            updateState(
                cameraIndex,
                QStringLiteral("HATA"),
                QStringLiteral("red")
            );
        }
    }

    updateButtons(cameraIndex);
}

void MainWindow::stopCamera(int cameraIndex)
{
    if (cameraIndex < 0 || cameraIndex >= CameraCount)
        return;

    if (m_recordingSessionActive &&
        (m_individualRecordingActive[cameraIndex] ||
         m_panoramaRecordingActive))
    {
        QMessageBox::information(
            this,
            QStringLiteral("Kayıt devam ediyor"),
            QStringLiteral(
                "Kayıt sırasında kullanılan kamera durdurulamaz. "
                "Önce kaydı bitir."
            )
        );
        return;
    }

    if (m_streams[cameraIndex])
        m_streams[cameraIndex]->stop();

    updateState(
        cameraIndex,
        QStringLiteral("DURDU"),
        QStringLiteral("#666")
    );
    updateButtons(cameraIndex);
}

void MainWindow::stopAllCameras()
{
    if (m_recordingSessionActive)
        stopRecordingSession();

    for (int cameraIndex = 0;
         cameraIndex < CameraCount;
         ++cameraIndex)
    {
        if (m_streams[cameraIndex])
            m_streams[cameraIndex]->stop();
    }

    for (int position = 0;
         position < CameraCount;
         ++position)
    {
        if (m_videoWidgets[position])
            m_videoWidgets[position]->clearFrame();

        const int cameraIndex = cameraAtPosition(position);

        if (cameraIndex >= 0)
        {
            updateState(
                cameraIndex,
                QStringLiteral("DURDU"),
                QStringLiteral("#666")
            );
            updateButtons(cameraIndex);
        }
    }
}

void MainWindow::openSettings()
{
    if (m_recordingSessionActive)
    {
        QMessageBox::information(
            this,
            QStringLiteral("Kayıt devam ediyor"),
            QStringLiteral("Kamera ayarlarından önce kaydı bitir.")
        );
        return;
    }

    CameraSettingsDialog dialog(m_configs, this);

    if (dialog.exec() != QDialog::Accepted)
        return;

    m_configs = dialog.cameraConfigs();
    rebuildStreams();
    m_statusLabel->setText(
        QStringLiteral("Ayarlar uygulandı. Kameraları yeniden başlat.")
    );
}

void MainWindow::connectStreamSignals(int cameraIndex)
{
    CameraStream *stream = m_streams[cameraIndex].get();

    connect(
        stream,
        &CameraStream::stateChanged,
        this,
        [this, cameraIndex](bool running)
        {
            updateState(
                cameraIndex,
                running
                    ? QStringLiteral("CANLI")
                    : QStringLiteral("DURDU"),
                running
                    ? QStringLiteral("green")
                    : QStringLiteral("#666")
            );
            updateButtons(cameraIndex);
        }
    );

    connect(
        stream,
        &CameraStream::statusMessage,
        this,
        [this, cameraIndex](const QString &message)
        {
            m_statusLabel->setText(
                QStringLiteral("Kamera %1: %2")
                    .arg(cameraIndex + 1)
                    .arg(message)
            );
        }
    );

    connect(
        stream,
        &CameraStream::errorOccurred,
        this,
        [this, cameraIndex](const QString &message)
        {
            updateState(
                cameraIndex,
                QStringLiteral("HATA"),
                QStringLiteral("red")
            );
            m_statusLabel->setText(
                QStringLiteral("Kamera %1 hatası: %2")
                    .arg(cameraIndex + 1)
                    .arg(message)
            );
            updateButtons(cameraIndex);
        }
    );

    connect(
        stream,
        &CameraStream::frameReady,
        this,
        [this](int index, const QImage &frame)
        {
            if (index >= 0 && index < CameraCount)
                m_latestFrames[index] = frame;
        }
    );
}

void MainWindow::updateState(
    int cameraIndex,
    const QString &text,
    const QString &color)
{
    const int position = positionOfCamera(cameraIndex);

    if (position < 0 || !m_stateLabels[position])
        return;

    m_stateLabels[position]->setText(text);
    m_stateLabels[position]->setStyleSheet(
        QStringLiteral(
            "font-weight:700;color:%1;padding:4px;"
        ).arg(color)
    );
}

void MainWindow::updateButtons(int cameraIndex)
{
    const int position = positionOfCamera(cameraIndex);

    if (position < 0)
        return;

    const bool exists = static_cast<bool>(m_streams[cameraIndex]);
    const bool running =
        exists && m_streams[cameraIndex]->isRunning();

    if (m_startButtons[position])
        m_startButtons[position]->setEnabled(
            exists && !running && !m_recordingSessionActive
        );

    if (m_stopButtons[position])
        m_stopButtons[position]->setEnabled(
            exists && running && !m_recordingSessionActive
        );
}

void MainWindow::updatePanelTexts()
{
    for (int position = 0;
         position < CameraCount;
         ++position)
    {
        const int cameraIndex = cameraAtPosition(position);

        if (cameraIndex < 0)
            continue;

        const CameraConfig &config = m_configs[cameraIndex];

        if (m_titleLabels[position])
        {
            m_titleLabels[position]->setText(
                QStringLiteral("Kamera %1 — %2 — %3 — %4x%5")
                    .arg(cameraIndex + 1)
                    .arg(config.devicePath)
                    .arg(config.pixelFormat)
                    .arg(config.width)
                    .arg(config.height)
            );
        }

        if (m_orderBoxes[position])
        {
            const QSignalBlocker blocker(m_orderBoxes[position]);
            m_orderBoxes[position]->setCurrentIndex(
                m_orderBoxes[position]->findData(cameraIndex)
            );
        }
    }
}

void MainWindow::changeCameraAtPosition(
    int position,
    int selectedCameraIndex)
{
    if (m_recordingSessionActive)
    {
        updatePanelTexts();
        QMessageBox::information(
            this,
            QStringLiteral("Kayıt devam ediyor"),
            QStringLiteral("Panorama sırası kayıt sırasında değiştirilemez.")
        );
        return;
    }

    if (position < 0 || position >= CameraCount ||
        selectedCameraIndex < 0 || selectedCameraIndex >= CameraCount)
    {
        return;
    }

    if (m_displayOrder[position] == selectedCameraIndex)
        return;

    const int otherPosition = positionOfCamera(selectedCameraIndex);

    if (otherPosition < 0)
        return;

    std::swap(
        m_displayOrder[position],
        m_displayOrder[otherPosition]
    );

    updatePanelTexts();
    rebuildStreams();

    m_statusLabel->setText(
        QStringLiteral(
            "Panorama sırası değiştirildi. Kameraları yeniden başlat."
        )
    );
}

int MainWindow::positionOfCamera(int cameraIndex) const
{
    for (int position = 0;
         position < CameraCount;
         ++position)
    {
        if (m_displayOrder[position] == cameraIndex)
            return position;
    }

    return -1;
}

int MainWindow::cameraAtPosition(int position) const
{
    if (position < 0 || position >= CameraCount)
        return -1;

    return m_displayOrder[position];
}

void MainWindow::chooseRecordingDirectory()
{
    const QString initialDirectory =
        QDir(m_recordingDirectory).exists()
            ? m_recordingDirectory
            : QDir::homePath();

    const QString selected = QFileDialog::getExistingDirectory(
        this,
        QStringLiteral("Kayıt klasörünü seç"),
        initialDirectory,
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks
    );

    if (selected.isEmpty())
        return;

    m_recordingDirectory = selected;

    QSettings settings(
        QStringLiteral("MultiCamStudio"),
        QStringLiteral("MultiCamStudio")
    );
    settings.setValue(
        QStringLiteral("recordingDirectory"),
        m_recordingDirectory
    );

    updateRecordingUi();
}

bool MainWindow::ensureRecordingDirectory()
{
    if (m_recordingDirectory.isEmpty() ||
        !QDir(m_recordingDirectory).exists())
    {
        chooseRecordingDirectory();
    }

    if (m_recordingDirectory.isEmpty() ||
        !QDir(m_recordingDirectory).exists())
    {
        return false;
    }

    QFileInfo info(m_recordingDirectory);

    if (!info.isWritable())
    {
        QMessageBox::critical(
            this,
            QStringLiteral("Klasör yazılamıyor"),
            QStringLiteral(
                "Seçilen klasöre yazma izni yok:\n%1"
            ).arg(m_recordingDirectory)
        );
        return false;
    }

    return true;
}

QString MainWindow::recordingBaseName() const
{
    return QStringLiteral("REC_%1")
        .arg(
            QDateTime::currentDateTime().toString(
                QStringLiteral("yyyy-MM-dd_HH-mm-ss")
            )
        );
}

QString MainWindow::individualRecordingPath(
    int cameraIndex,
    const QString &baseName) const
{
    return QDir(m_recordingDirectory).filePath(
        QStringLiteral("%1_CAMERA%2.avi")
            .arg(baseName)
            .arg(cameraIndex + 1)
    );
}

QString MainWindow::panoramaRecordingPath(
    const QString &baseName) const
{
    return QDir(m_recordingDirectory).filePath(
        QStringLiteral("%1_PANORAMA.avi").arg(baseName)
    );
}

void MainWindow::startRecordingSession()
{
    if (m_recordingSessionActive)
        return;

    bool anyIndividualSelected = false;

    for (int position = 0;
         position < CameraCount;
         ++position)
    {
        if (m_recordChecks[position]->isChecked())
        {
            anyIndividualSelected = true;
            break;
        }
    }

    if (!anyIndividualSelected &&
        !m_panoramaRecordCheck->isChecked())
    {
        QMessageBox::information(
            this,
            QStringLiteral("Kayıt seçilmedi"),
            QStringLiteral(
                "En az bir kameranın ayrı kaydını veya panoramik kaydı seç."
            )
        );
        return;
    }

    if (!ensureRecordingDirectory())
        return;

    /* Seçilen kayıtların ihtiyaç duyduğu kameraları canlı başlat. */
    for (int cameraIndex = 0;
         cameraIndex < CameraCount;
         ++cameraIndex)
    {
        const int position = positionOfCamera(cameraIndex);
        const bool required =
            m_panoramaRecordCheck->isChecked() ||
            (position >= 0 && m_recordChecks[position]->isChecked());

        if (!required)
            continue;

        if (!m_streams[cameraIndex])
        {
            QMessageBox::critical(
                this,
                QStringLiteral("Kamera bulunamadı"),
                QStringLiteral(
                    "Kamera %1 kayıt için gerekli fakat aygıt bulunamadı."
                ).arg(cameraIndex + 1)
            );
            return;
        }

        if (!m_streams[cameraIndex]->isRunning())
            startCamera(cameraIndex);

        if (!m_streams[cameraIndex]->isRunning())
        {
            QMessageBox::critical(
                this,
                QStringLiteral("Kamera başlatılamadı"),
                QStringLiteral(
                    "Kamera %1 başlatılamadığı için kayıt başlamadı."
                ).arg(cameraIndex + 1)
            );
            return;
        }
    }

    m_activeRecordingBaseName = recordingBaseName();
    m_individualRecordingActive.fill(false);

    if (!startSelectedIndividualRecordings(m_activeRecordingBaseName))
    {
        stopRecordingSession();
        return;
    }

    if (m_panoramaRecordCheck->isChecked() &&
        !startPanoramaRecording(m_activeRecordingBaseName))
    {
        stopRecordingSession();
        return;
    }

    m_recordingAccumulatedMilliseconds = 0;
    m_recordingSegmentTimer.restart();
    m_recordingSessionPaused = false;
    m_recordingSessionActive = true;

    m_recordingUiTimer.start();
    updateRecordingUi();

    m_statusLabel->setText(
        QStringLiteral("Kayıt başladı: %1")
            .arg(m_recordingDirectory)
    );
}

bool MainWindow::startSelectedIndividualRecordings(
    const QString &baseName)
{
    for (int position = 0;
         position < CameraCount;
         ++position)
    {
        if (!m_recordChecks[position]->isChecked())
            continue;

        const int cameraIndex = cameraAtPosition(position);

        if (cameraIndex < 0 || !m_streams[cameraIndex])
            return false;

        const QString path = individualRecordingPath(
            cameraIndex,
            baseName
        );

        if (!m_streams[cameraIndex]->startRecording(path))
        {
            QMessageBox::critical(
                this,
                QStringLiteral("Kayıt açılamadı"),
                QStringLiteral(
                    "Kamera %1 için AVI dosyası açılamadı:\n%2"
                )
                    .arg(cameraIndex + 1)
                    .arg(path)
            );
            return false;
        }

        m_individualRecordingActive[cameraIndex] = true;
    }

    return true;
}

bool MainWindow::startPanoramaRecording(const QString &baseName)
{
    for (int cameraIndex = 0;
         cameraIndex < CameraCount;
         ++cameraIndex)
    {
        if (!m_streams[cameraIndex] ||
            !m_streams[cameraIndex]->isRunning())
        {
            return false;
        }
    }

    /*
     * Tüm kameralar aynı panel boyutuna ölçeklenir. Çıkış genişliği dört
     * panelin yan yana toplamıdır. MJPG/AVI seçimi CPU yükünü ve dosya
     * güvenilirliğini dengeler; canlı capture pipeline yeniden açılmaz.
     */
    const int panelWidth = 512;
    const int panelHeight = 616;
    const cv::Size panoramaSize(
        panelWidth * CameraCount,
        panelHeight
    );

    double fps = 30.0;

    if (m_configs[0].fpsDenominator > 0)
    {
        fps = static_cast<double>(m_configs[0].fpsNumerator) /
              m_configs[0].fpsDenominator;
    }

    if (fps < 1.0 || fps > 60.0)
        fps = 21.0;

    const QString path = panoramaRecordingPath(baseName);
    const int fourcc = cv::VideoWriter::fourcc('M', 'J', 'P', 'G');

    if (!m_panoramaWriter.open(
            path.toStdString(),
            fourcc,
            fps,
            panoramaSize,
            true))
    {
        QMessageBox::critical(
            this,
            QStringLiteral("Panorama kaydı açılamadı"),
            QStringLiteral("AVI dosyası açılamadı:\n%1").arg(path)
        );
        return false;
    }

    m_panoramaRecordingActive = true;
    m_panoramaWriteTimer.start(
        std::max(1, static_cast<int>(1000.0 / fps))
    );
    return true;
}

void MainWindow::pauseOrResumeRecording()
{
    if (!m_recordingSessionActive)
        return;

    if (!m_recordingSessionPaused)
    {
        if (m_recordingSegmentTimer.isValid())
        {
            m_recordingAccumulatedMilliseconds +=
                m_recordingSegmentTimer.elapsed();
        }

        m_recordingSessionPaused = true;
        m_panoramaWriteTimer.stop();

        for (int cameraIndex = 0;
             cameraIndex < CameraCount;
             ++cameraIndex)
        {
            if (m_individualRecordingActive[cameraIndex] &&
                m_streams[cameraIndex])
            {
                m_streams[cameraIndex]->pauseRecording();
            }
        }
    }
    else
    {
        m_recordingSegmentTimer.restart();
        m_recordingSessionPaused = false;

        for (int cameraIndex = 0;
             cameraIndex < CameraCount;
             ++cameraIndex)
        {
            if (m_individualRecordingActive[cameraIndex] &&
                m_streams[cameraIndex])
            {
                m_streams[cameraIndex]->resumeRecording();
            }
        }

        if (m_panoramaRecordingActive)
        {
            double fps = 21.0;

            if (m_configs[0].fpsDenominator > 0)
            {
                fps = static_cast<double>(m_configs[0].fpsNumerator) /
                      m_configs[0].fpsDenominator;
            }

            if (fps < 1.0 || fps > 60.0)
                fps = 21.0;

            m_panoramaWriteTimer.start(
                std::max(1, static_cast<int>(1000.0 / fps))
            );
        }
    }

    updateRecordingUi();
}

void MainWindow::stopRecordingSession()
{
    bool hasIndividualRecording = false;

    for (const auto &stream : m_streams)
    {
        if (stream && stream->isRecording())
        {
            hasIndividualRecording = true;
            break;
        }
    }

    if (!m_recordingSessionActive &&
        !m_panoramaRecordingActive &&
        !hasIndividualRecording)
    {
        return;
    }

    m_recordingUiTimer.stop();
    m_panoramaWriteTimer.stop();

    for (int cameraIndex = 0;
         cameraIndex < CameraCount;
         ++cameraIndex)
    {
        if (m_streams[cameraIndex] &&
            m_streams[cameraIndex]->isRecording())
        {
            m_streams[cameraIndex]->stopRecording();
        }
    }

    stopPanoramaRecording();

    m_individualRecordingActive.fill(false);
    m_recordingSessionActive = false;
    m_recordingSessionPaused = false;

    updateRecordingUi();

    if (!m_activeRecordingBaseName.isEmpty())
    {
        m_statusLabel->setText(
            QStringLiteral("Kayıt tamamlandı: %1")
                .arg(m_recordingDirectory)
        );
    }
}

void MainWindow::stopPanoramaRecording()
{
    m_panoramaWriteTimer.stop();

    if (m_panoramaWriter.isOpened())
        m_panoramaWriter.release();

    m_panoramaRecordingActive = false;
}

qint64 MainWindow::recordingElapsedMilliseconds() const
{
    if (!m_recordingSessionActive ||
        m_recordingSessionPaused ||
        !m_recordingSegmentTimer.isValid())
    {
        return m_recordingAccumulatedMilliseconds;
    }

    return m_recordingAccumulatedMilliseconds +
           m_recordingSegmentTimer.elapsed();
}

int MainWindow::selectedDurationMilliseconds() const
{
    const int minutes = m_durationBox
        ? m_durationBox->currentData().toInt()
        : 1;

    return std::max(1, minutes) * 60 * 1000;
}

void MainWindow::updateRecordingClock()
{
    if (!m_recordingSessionActive)
        return;

    const qint64 elapsed = recordingElapsedMilliseconds();

    if (elapsed >= selectedDurationMilliseconds())
    {
        stopRecordingSession();
        return;
    }

    updateRecordingUi();
}

void MainWindow::updateRecordingUi()
{
    if (m_recordingFolderLabel)
    {
        m_recordingFolderLabel->setText(
            m_recordingDirectory.isEmpty()
                ? QStringLiteral("İlk kayıtta klasör seçilecek")
                : m_recordingDirectory
        );
        m_recordingFolderLabel->setToolTip(m_recordingDirectory);
    }

    const qint64 totalSeconds =
        recordingElapsedMilliseconds() / 1000;
    const qint64 hours = totalSeconds / 3600;
    const qint64 minutes = (totalSeconds % 3600) / 60;
    const qint64 seconds = totalSeconds % 60;

    if (m_recordingTimeLabel)
    {
        m_recordingTimeLabel->setText(
            QStringLiteral("REC %1%2:%3:%4")
                .arg(
                    m_recordingSessionPaused
                        ? QStringLiteral("DURAKLATILDI ")
                        : QString()
                )
                .arg(hours, 2, 10, QLatin1Char('0'))
                .arg(minutes, 2, 10, QLatin1Char('0'))
                .arg(seconds, 2, 10, QLatin1Char('0'))
        );

        m_recordingTimeLabel->setStyleSheet(
            QStringLiteral("font-weight:700;color:%1;padding:4px;")
                .arg(
                    m_recordingSessionActive
                        ? (m_recordingSessionPaused
                               ? QStringLiteral("#c47f00")
                               : QStringLiteral("red"))
                        : QStringLiteral("#666")
                )
        );
    }

    if (m_startRecordingButton)
        m_startRecordingButton->setEnabled(!m_recordingSessionActive);

    if (m_pauseRecordingButton)
    {
        m_pauseRecordingButton->setEnabled(m_recordingSessionActive);
        m_pauseRecordingButton->setText(
            m_recordingSessionPaused
                ? QStringLiteral("Kayda Devam Et")
                : QStringLiteral("Kaydı Duraklat")
        );
    }

    if (m_stopRecordingButton)
        m_stopRecordingButton->setEnabled(m_recordingSessionActive);

    if (m_chooseFolderButton)
        m_chooseFolderButton->setEnabled(!m_recordingSessionActive);

    if (m_durationBox)
        m_durationBox->setEnabled(!m_recordingSessionActive);

    if (m_panoramaRecordCheck)
        m_panoramaRecordCheck->setEnabled(!m_recordingSessionActive);

    if (m_settingsButton)
        m_settingsButton->setEnabled(!m_recordingSessionActive);

    for (int position = 0;
         position < CameraCount;
         ++position)
    {
        if (m_orderBoxes[position])
            m_orderBoxes[position]->setEnabled(!m_recordingSessionActive);

        if (m_recordChecks[position])
            m_recordChecks[position]->setEnabled(!m_recordingSessionActive);

        const int cameraIndex = cameraAtPosition(position);

        if (cameraIndex >= 0)
            updateButtons(cameraIndex);
    }
}

cv::Mat MainWindow::buildPanoramaFrame() const
{
    constexpr int PanelWidth = 512;
    constexpr int PanelHeight = 616;

    std::vector<cv::Mat> panels;
    panels.reserve(CameraCount);

    for (int position = 0;
         position < CameraCount;
         ++position)
    {
        const int cameraIndex = cameraAtPosition(position);

        if (cameraIndex < 0 || m_latestFrames[cameraIndex].isNull())
            return {};

        const QImage rgbImage =
            m_latestFrames[cameraIndex]
                .convertToFormat(QImage::Format_RGB888);

        cv::Mat rgb(
            rgbImage.height(),
            rgbImage.width(),
            CV_8UC3,
            const_cast<uchar *>(rgbImage.constBits()),
            static_cast<size_t>(rgbImage.bytesPerLine())
        );

        cv::Mat bgr;
        cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);

        cv::Mat resized;
        cv::resize(
            bgr,
            resized,
            cv::Size(PanelWidth, PanelHeight),
            0.0,
            0.0,
            cv::INTER_AREA
        );

        panels.push_back(resized);
    }

    cv::Mat panorama;
    cv::hconcat(panels, panorama);

    const QString wallClock =
        QDateTime::currentDateTime().toString(
            QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")
        );

    const qint64 totalSeconds =
        recordingElapsedMilliseconds() / 1000;

    const QString text = QStringLiteral("%1   REC %2:%3:%4")
        .arg(wallClock)
        .arg(totalSeconds / 3600, 2, 10, QLatin1Char('0'))
        .arg((totalSeconds % 3600) / 60, 2, 10, QLatin1Char('0'))
        .arg(totalSeconds % 60, 2, 10, QLatin1Char('0'));

    cv::rectangle(
        panorama,
        cv::Rect(0, 0, std::min(760, panorama.cols), 36),
        cv::Scalar(0, 0, 0),
        cv::FILLED
    );

    cv::putText(
        panorama,
        text.toStdString(),
        cv::Point(8, 25),
        cv::FONT_HERSHEY_SIMPLEX,
        0.65,
        cv::Scalar(0, 0, 255),
        2,
        cv::LINE_AA
    );

    return panorama;
}

void MainWindow::writePanoramaFrame()
{
    if (!m_recordingSessionActive ||
        m_recordingSessionPaused ||
        !m_panoramaRecordingActive ||
        !m_panoramaWriter.isOpened())
    {
        return;
    }

    const cv::Mat panorama = buildPanoramaFrame();

    if (!panorama.empty())
        m_panoramaWriter.write(panorama);
}

void MainWindow::centerOnScreen()
{
    QScreen *screen = QGuiApplication::primaryScreen();

    if (!screen)
        return;

    QRect geometry = frameGeometry();
    geometry.moveCenter(screen->availableGeometry().center());
    move(geometry.topLeft());
}
