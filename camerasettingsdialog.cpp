#include "camerasettingsdialog.h"

#include "cameramodecatalog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QWidget>

CameraSettingsDialog::CameraSettingsDialog(
    const std::array<CameraConfig, CameraCount> &configs,
    QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(
        QStringLiteral("Kamera Ayarları")
    );

    resize(780, 680);

    auto *root =
        new QVBoxLayout(this);

    auto *scroll =
        new QScrollArea(this);

    scroll->setWidgetResizable(true);

    auto *content =
        new QWidget(scroll);

    auto *contentLayout =
        new QVBoxLayout(content);

    for (int i = 0;
         i < CameraCount;
         ++i)
    {
        auto *group =
            new QGroupBox(
                QStringLiteral(
                    "Kamera %1"
                )
                    .arg(i + 1),
                content
            );

        auto *form =
            new QFormLayout(group);

        m_deviceEdits[i] =
            new QLineEdit(
                configs[i].devicePath,
                group
            );

        m_formatBoxes[i] =
            new QComboBox(group);

        m_formatBoxes[i]->addItems(
            CameraModeCatalog::formats()
        );

        int index =
            m_formatBoxes[i]->findText(
                configs[i].pixelFormat
            );

        if (index >= 0)
            m_formatBoxes[i]
                ->setCurrentIndex(index);

        m_resolutionBoxes[i] =
            new QComboBox(group);

        m_resolutionBoxes[i]->addItems(
            CameraModeCatalog::resolutions()
        );

        index =
            m_resolutionBoxes[i]->findText(
                QStringLiteral("%1x%2")
                    .arg(configs[i].width)
                    .arg(configs[i].height)
            );

        if (index >= 0)
            m_resolutionBoxes[i]
                ->setCurrentIndex(index);

        m_rotationBoxes[i] =
            new QComboBox(group);

        m_rotationBoxes[i]->addItem(
            QStringLiteral("0°"),
            0
        );

        m_rotationBoxes[i]->addItem(
            QStringLiteral("90°"),
            90
        );

        m_rotationBoxes[i]->addItem(
            QStringLiteral("180°"),
            180
        );

        m_rotationBoxes[i]->addItem(
            QStringLiteral("270°"),
            270
        );

        index =
            m_rotationBoxes[i]->findData(
                configs[i].rotationDegrees
            );

        if (index >= 0)
            m_rotationBoxes[i]
                ->setCurrentIndex(index);

        m_formatNotes[i] =
            new QLabel(group);

        m_formatNotes[i]->setWordWrap(true);

        form->addRow(
            QStringLiteral("Aygıt:"),
            m_deviceEdits[i]
        );

        form->addRow(
            QStringLiteral("Format:"),
            m_formatBoxes[i]
        );

        form->addRow(
            QStringLiteral("Çözünürlük:"),
            m_resolutionBoxes[i]
        );

        form->addRow(
            QStringLiteral("Döndürme:"),
            m_rotationBoxes[i]
        );

        form->addRow(
            QStringLiteral("Yakalama yolu:"),
            m_formatNotes[i]
        );

        connect(
            m_formatBoxes[i],
            qOverload<int>(
                &QComboBox::currentIndexChanged
            ),
            this,
            [this, i](int)
            {
                updateFormatNote(i);
            }
        );

        updateFormatNote(i);

        contentLayout->addWidget(group);
    }

    contentLayout->addStretch();

    scroll->setWidget(content);
    root->addWidget(scroll, 1);

    auto *buttons =
        new QDialogButtonBox(
            QDialogButtonBox::Save |
            QDialogButtonBox::Cancel,
            this
        );

    buttons->button(
        QDialogButtonBox::Save
    )->setText(
        QStringLiteral("Uygula")
    );

    buttons->button(
        QDialogButtonBox::Cancel
    )->setText(
        QStringLiteral("Vazgeç")
    );

    connect(
        buttons,
        &QDialogButtonBox::accepted,
        this,
        &QDialog::accept
    );

    connect(
        buttons,
        &QDialogButtonBox::rejected,
        this,
        &QDialog::reject
    );

    root->addWidget(buttons);
}

void CameraSettingsDialog::updateFormatNote(
    int index)
{
    if (index < 0 ||
        index >= CameraCount ||
        !m_formatNotes[index])
    {
        return;
    }

    const QString format =
        m_formatBoxes[index]
            ->currentText();

    if (CameraModeCatalog::isRawBayerFormat(
            format))
    {
        m_formatNotes[index]->setText(
            QStringLiteral(
                "Ham V4L2 + Bayer demosaic"
            )
        );

        m_formatNotes[index]->setStyleSheet(
            QStringLiteral(
                "color:#7a5200;"
            )
        );
    }
    else if (CameraModeCatalog::isRawGrayFormat(
                 format))
    {
        m_formatNotes[index]->setText(
            QStringLiteral(
                "Ham V4L2 + bit derinliği indirgeme"
            )
        );

        m_formatNotes[index]->setStyleSheet(
            QStringLiteral(
                "color:#7a5200;"
            )
        );
    }
    else if (CameraModeCatalog::isExperimentalFormat(
                 format))
    {
        m_formatNotes[index]->setText(
            QStringLiteral(
                "Deneysel TP31 decoder; üretici packing "
                "bilgisi gerekebilir"
            )
        );

        m_formatNotes[index]->setStyleSheet(
            QStringLiteral(
                "color:#b00020;"
                "font-weight:700;"
            )
        );
    }
    else
    {
        m_formatNotes[index]->setText(
            QStringLiteral(
                "GStreamer → BGR"
            )
        );

        m_formatNotes[index]->setStyleSheet(
            QStringLiteral(
                "color:#00695c;"
            )
        );
    }
}

std::array<
    CameraConfig,
    CameraSettingsDialog::CameraCount
>
CameraSettingsDialog::cameraConfigs() const
{
    std::array<
        CameraConfig,
        CameraCount
    > result{};

    for (int i = 0;
         i < CameraCount;
         ++i)
    {
        CameraConfig config;

        config.cameraIndex = i;

        config.devicePath =
            m_deviceEdits[i]
                ->text()
                .trimmed();

        config.pixelFormat =
            m_formatBoxes[i]
                ->currentText();

        const QStringList size =
            m_resolutionBoxes[i]
                ->currentText()
                .split('x');

        config.width =
            size.size() == 2
                ? size[0].toInt()
                : 616;

        config.height =
            size.size() == 2
                ? size[1].toInt()
                : 512;

        config.rotationDegrees =
            m_rotationBoxes[i]
                ->currentData()
                .toInt();

        config.displayName =
            QStringLiteral(
                "Kamera %1 — %2"
            )
                .arg(i + 1)
                .arg(config.devicePath);

        result[i] = config;
    }

    return result;
}
