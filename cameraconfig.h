#pragma once

#include <QString>

/*
 * Kamera veya video kaynağının türü.
 */
enum class CameraSourceType
{
    TestPattern,
    V4L2Device,
    VideoFile
};

/*
 * Tek bir kamera/video kaynağının çalışma ayarları.
 *
 * Burada fiziksel kameraya ait sahte bir çözünürlük veya piksel formatı
 * varsayılmaz. devicePath, pixelFormat, width, height ve FPS değerleri
 * MainWindow::initializeConfigs() içinde her kamera için açıkça atanır.
 */
struct CameraConfig
{
    int cameraIndex = -1;

    QString displayName;

    CameraSourceType sourceType =
        CameraSourceType::V4L2Device;

    /* Linux V4L2 aygıt yolu: /dev/video0, /dev/video1, ... */
    QString devicePath;

    /* VideoFile modunda açılacak kayıt dosyası. */
    QString videoFilePath;

    /* Örnek: UYVY. Gerçek değer MainWindow tarafından atanır. */
    QString pixelFormat = QStringLiteral("UYVY");

    int width = 616;
    int height = 512;

    int fpsNumerator = 31;
    int fpsDenominator = 1;

    int testPattern = 0;

    QString videoSink;
    bool sync = false;

    /* VideoFile modunda dosya bittiğinde başa dön. */
    bool loopVideo = true;

    /* Video dosyası panorama testi için kırpılacaksa kullanılır. */
    double cropStartRatio = 0.0;
    double cropWidthRatio = 1.0;

    /* Saat yönünde ekran dönüşü: 0, 90, 180 veya 270. */
    int rotationDegrees = 0;
};
