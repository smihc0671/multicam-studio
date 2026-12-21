#include "cameramodecatalog.h"

QStringList CameraModeCatalog::formats()
{
    return {
        QStringLiteral("TP31"),
        QStringLiteral("RGGB"),
        QStringLiteral("RG10"),
        QStringLiteral("RG12"),
        QStringLiteral("AB24"),
        QStringLiteral("BX24"),
        QStringLiteral("XR24"),
        QStringLiteral("XB24"),
        QStringLiteral("RX24"),
        QStringLiteral("UYVY"),
        QStringLiteral("YUYV"),
        QStringLiteral("NV16"),
        QStringLiteral("VYUY"),
        QStringLiteral("GREY"),
        QStringLiteral("Y10"),
        QStringLiteral("Y12")
    };
}

QStringList CameraModeCatalog::resolutions()
{
    return {
        QStringLiteral("2464x2064"),
        QStringLiteral("1232x1032"),
        QStringLiteral("816x688"),
        QStringLiteral("616x512"),
        QStringLiteral("488x408"),
        QStringLiteral("408x344"),
        QStringLiteral("352x288"),
        QStringLiteral("304x256")
    };
}

bool CameraModeCatalog::isRawBayerFormat(
    const QString &format)
{
    const QString value =
        format.trimmed().toUpper();

    return
        value == QStringLiteral("RGGB") ||
        value == QStringLiteral("RG10") ||
        value == QStringLiteral("RG12");
}

bool CameraModeCatalog::isRawGrayFormat(
    const QString &format)
{
    const QString value =
        format.trimmed().toUpper();

    return
        value == QStringLiteral("Y10") ||
        value == QStringLiteral("Y12");
}

bool CameraModeCatalog::isExperimentalFormat(
    const QString &format)
{
    return
        format.trimmed().toUpper() ==
        QStringLiteral("TP31");
}

bool CameraModeCatalog::usesRawCapture(
    const QString &format)
{
    return
        isRawBayerFormat(format) ||
        isRawGrayFormat(format) ||
        isExperimentalFormat(format);
}
