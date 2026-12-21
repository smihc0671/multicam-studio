#include "videowidget.h"

#include <QPainter>
#include <QPaintEvent>
#include <QSizePolicy>

#include <algorithm>
#include <cmath>

VideoWidget::VideoWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(80, 80);

    /*
     * Widget yatayda genişleyebilir.
     * Dikey tercih edilen boyut görüntünün gerçek oranından hesaplanır.
     */
    QSizePolicy policy(
        QSizePolicy::Expanding,
        QSizePolicy::Preferred
    );

    policy.setHeightForWidth(true);
    setSizePolicy(policy);

    setAutoFillBackground(false);
}

double VideoWidget::currentAspectRatio() const
{
    if (!m_frame.isNull() &&
        m_frame.width() > 0 &&
        m_frame.height() > 0)
    {
        return static_cast<double>(
                   m_frame.width()
               ) /
               static_cast<double>(
                   m_frame.height()
               );
    }

    return m_aspectRatio;
}

bool VideoWidget::hasHeightForWidth() const
{
    return true;
}

int VideoWidget::heightForWidth(int width) const
{
    const double ratio =
        currentAspectRatio();

    if (width <= 0 ||
        !std::isfinite(ratio) ||
        ratio <= 0.0)
    {
        return 80;
    }

    return std::max(
        80,
        static_cast<int>(
            std::lround(
                static_cast<double>(width) /
                ratio
            )
        )
    );
}

QSize VideoWidget::sizeHint() const
{
    /*
     * Dört kamera yan yana bulunduğundan
     * her panel için dengeli başlangıç genişliği.
     */
    const int preferredWidth = 320;

    return QSize(
        preferredWidth,
        heightForWidth(preferredWidth)
    );
}

void VideoWidget::setFrame(
    const QImage &image)
{
    if (image.isNull())
        return;

    const double previousRatio =
        currentAspectRatio();

    m_frame = image;

    const double newRatio =
        currentAspectRatio();

    /*
     * Çözünürlük veya döndürme nedeniyle görüntü oranı değiştiyse
     * Qt yerleşimine widget geometrisini yeniden hesaplat.
     */
    if (std::abs(
            previousRatio -
            newRatio
        ) > 0.001)
    {
        m_aspectRatio = newRatio;
        updateGeometry();
    }

    update();
}

void VideoWidget::clearFrame()
{
    m_frame = QImage();

    /*
     * Son görüntünün oranını koruyoruz.
     * Kamera yeniden başladığında panel aniden şekil değiştirmez.
     */
    update();
}

void VideoWidget::paintEvent(
    QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);

    /*
     * Görüntünün sığmadığı alanlar siyah gösterilir.
     */
    painter.fillRect(
        rect(),
        Qt::black
    );

    if (m_frame.isNull())
        return;

    painter.setRenderHint(
        QPainter::SmoothPixmapTransform,
        true
    );

    /*
     * KeepAspectRatio:
     *
     * - Görüntüyü bozmaz.
     * - Görüntüyü uzatmaz.
     * - Kenarlarını kırpmaz.
     * - Her çözünürlükte tam kareyi gösterir.
     */
    const QSize scaledSize =
        m_frame.size().scaled(
            size(),
            Qt::KeepAspectRatio
        );

    const QRect targetRect(
        QPoint(
            (
                width() -
                scaledSize.width()
            ) /
                2,
            (
                height() -
                scaledSize.height()
            ) /
                2
        ),
        scaledSize
    );

    painter.drawImage(
        targetRect,
        m_frame
    );
}
