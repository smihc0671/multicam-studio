#pragma once

#include <QImage>
#include <QSize>
#include <QWidget>

class VideoWidget final : public QWidget
{
    Q_OBJECT

public:
    explicit VideoWidget(QWidget *parent = nullptr);

    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;
    QSize sizeHint() const override;

public slots:
    void setFrame(const QImage &image);
    void clearFrame();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    double currentAspectRatio() const;

private:
    QImage m_frame;

    /*
     * Henüz görüntü gelmeden önce kullanılacak varsayılan oran.
     */
    double m_aspectRatio = 16.0 / 9.0;
};
