#pragma once

#include "cameraconfig.h"

#include <QDialog>

#include <array>

class QComboBox;
class QLabel;
class QLineEdit;

class CameraSettingsDialog final : public QDialog
{
    Q_OBJECT

public:
    static constexpr int CameraCount = 4;

    explicit CameraSettingsDialog(
        const std::array<CameraConfig, CameraCount> &configs,
        QWidget *parent = nullptr
    );

    std::array<CameraConfig, CameraCount>
    cameraConfigs() const;

private:
    void updateFormatNote(int index);

private:
    std::array<QLineEdit *, CameraCount>
        m_deviceEdits{};

    std::array<QComboBox *, CameraCount>
        m_formatBoxes{};

    std::array<QComboBox *, CameraCount>
        m_resolutionBoxes{};

    std::array<QComboBox *, CameraCount>
        m_rotationBoxes{};

    std::array<QLabel *, CameraCount>
        m_formatNotes{};
};
