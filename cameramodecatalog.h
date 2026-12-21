#pragma once

#include <QStringList>

class CameraModeCatalog final
{
public:
    static QStringList formats();
    static QStringList resolutions();

    static bool isRawBayerFormat(const QString &format);
    static bool isRawGrayFormat(const QString &format);
    static bool isExperimentalFormat(const QString &format);
    static bool usesRawCapture(const QString &format);
};
