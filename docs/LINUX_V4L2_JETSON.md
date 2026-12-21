# MultiCam Studio - Linux / Jetson / V4L2 Notları

Bu README, MultiCam Studio uygulamasının Windows/test-pattern geliştirme ortamından Linux / Jetson / V4L2 gerçek kamera ortamına taşınırken izlenecek adımları özetler.

## 1. Hedef Sistem

Hedef sistem:

- NVIDIA Jetson Orin NX
- JetPack / L4T R36.x
- Ubuntu 22.04 tabanlı Jetson Linux
- 4 adet V4L2 kamera cihazı
- GStreamer tabanlı görüntü aktarımı
- Qt arayüzüne gömülü kamera görüntüleri

L4T sürümü:

```bash
cat /etc/nv_tegra_release
```

JetPack paketi:

```bash
dpkg -l | grep nvidia-jetpack
```

## 2. Gerekli Paketler

```bash
sudo apt update
sudo apt install -y v4l-utils
sudo apt install -y gstreamer1.0-tools
sudo apt install -y gstreamer1.0-plugins-base
sudo apt install -y gstreamer1.0-plugins-good
sudo apt install -y gstreamer1.0-plugins-bad
sudo apt install -y gstreamer1.0-libav
sudo apt install -y libgstreamer1.0-dev
sudo apt install -y libgstreamer-plugins-base1.0-dev
```

Kontrol:

```bash
v4l2-ctl --version
gst-launch-1.0 --version
```

## 3. Kamera Node Kontrolü

```bash
ls -l /dev/video*
v4l2-ctl --list-devices
```

Kamera bilgisi:

```bash
v4l2-ctl -d /dev/video0 --all
```

Formatlar:

```bash
v4l2-ctl -d /dev/video0 --list-formats-ext
```

Frame akışı testi:

```bash
v4l2-ctl -d /dev/video0 --stream-mmap --stream-count=10
```

## 4. Varsayılan Kamera Ayarı

Projede şu default değerler kullanılacaktır:

```text
/dev/video0  616x512  UYVY  21 FPS
/dev/video1  616x512  UYVY  21 FPS
/dev/video2  616x512  UYVY  21 FPS
/dev/video3  616x512  UYVY  21 FPS
```

Kod tarafındaki karşılığı:

```cpp
cfg.devicePath = QString("/dev/video%1").arg(index);
cfg.width = 616;
cfg.height = 512;
cfg.pixelFormat = "UYVY";
cfg.fpsNumerator = 21;
cfg.fpsDenominator = 1;
```

## 5. TestPattern'den V4L2'ye Geçiş

Şu an kamera yokken arayüzü test edebilmek için:

```cpp
cfg.sourceType = CameraSourceType::TestPattern;
```

Linux / Jetson gerçek kamera kullanımında bu satır değiştirilecek:

```cpp
cfg.sourceType = CameraSourceType::V4L2Device;
```

## 6. Temel GStreamer Preview Pipeline

```bash
gst-launch-1.0 -v \
v4l2src device=/dev/video0 io-mode=2 do-timestamp=true ! \
"video/x-raw,format=UYVY,width=616,height=512,framerate=21/1" ! \
videoconvert ! \
autovideosink sync=false
```

FPS kaynaklı negotiation hatası alınırsa framerate kaldırılarak denenebilir:

```bash
gst-launch-1.0 -v \
v4l2src device=/dev/video0 io-mode=2 do-timestamp=true ! \
"video/x-raw,format=UYVY,width=616,height=512" ! \
videoconvert ! \
autovideosink sync=false
```

## 7. 90 Derece Döndürme

Görüntü yan gelirse:

```bash
gst-launch-1.0 -v \
v4l2src device=/dev/video0 io-mode=2 do-timestamp=true ! \
"video/x-raw,format=UYVY,width=616,height=512,framerate=21/1" ! \
videoconvert ! \
videoflip method=1 ! \
autovideosink sync=false
```

Method değerleri:

```text
0 = none
1 = clockwise
2 = rotate-180
3 = counterclockwise
4 = horizontal-flip
5 = vertical-flip
```

## 8. Tek Frame Kaydetme

PNG:

```bash
gst-launch-1.0 -e \
v4l2src device=/dev/video0 io-mode=2 num-buffers=1 do-timestamp=true ! \
"video/x-raw,format=UYVY,width=616,height=512,framerate=21/1" ! \
videoconvert ! \
pngenc ! \
filesink location=$HOME/cam0.png
```

Raw:

```bash
gst-launch-1.0 -e \
v4l2src device=/dev/video0 io-mode=2 num-buffers=1 do-timestamp=true ! \
"video/x-raw,format=UYVY,width=616,height=512,framerate=21/1" ! \
filesink location=$HOME/cam0.raw
```

UYVY raw frame boyutu:

```text
616 * 512 * 2 = 630784 byte
```

## 9. Video Kaydı

```bash
gst-launch-1.0 -e \
v4l2src device=/dev/video0 io-mode=2 do-timestamp=true ! \
"video/x-raw,format=UYVY,width=616,height=512,framerate=21/1" ! \
nvvidconv ! \
"video/x-raw(memory:NVMM),format=NV12" ! \
nvv4l2h264enc bitrate=8000000 ! \
h264parse ! \
qtmux ! \
filesink location=$HOME/cam0.mp4
```

MP4 kaydını düzgün kapatmak için terminalde `CTRL + C` kullanılmalıdır.

## 10. Pixel Format Eşleştirme

| V4L2 | GStreamer caps | Caps tipi |
|---|---|---|
| UYVY | UYVY | video/x-raw |
| YUYV | YUY2 | video/x-raw |
| GREY | GRAY8 | video/x-raw |
| NV16 | NV16 | video/x-raw |
| NV12 | NV12 | video/x-raw |
| BX24 | BGRx | video/x-raw |
| RX24 | RGBx | video/x-raw |
| XR24 | xRGB | video/x-raw |
| XB24 | xBGR | video/x-raw |
| RGGB | rggb | video/x-bayer |
| RG10 | rggb10le | video/x-bayer |
| RG12 | rggb12le | video/x-bayer |

Not: 10-bit Bayer formatları her GStreamer kurulumunda çalışmayabilir.

## 11. Sık Hatalar

### `/dev/video0` yok

```bash
ls -l /dev/video*
v4l2-ctl --list-devices
```

Kamera node oluşmamışsa driver, device-tree, CSI port/lane ve sensor probe kontrol edilmelidir.

### `Cannot open /dev/video0`

```bash
sudo fuser -v /dev/video0
sudo fuser -k /dev/video0
```

### `not-negotiated`

```bash
v4l2-ctl -d /dev/video0 --list-formats-ext
v4l2-ctl -d /dev/video0 --get-fmt-video
```

Caps içindeki format, width, height ve framerate değerleri kameranın desteklediği modla aynı olmalıdır.

### GStreamer penceresi çarpıdan kapanıyor ama pipeline durmuyor

```bash
pkill -f gst-launch-1.0
sudo fuser -k /dev/video0
```

## 12. Qt İçinde Pipeline Mantığı

CameraStream içinde üretilen temel V4L2 pipeline:

```text
v4l2src device=/dev/videoX do-timestamp=true io-mode=2 !
video/x-raw,format=UYVY,width=616,height=512,framerate=21/1 !
queue max-size-buffers=2 leaky=downstream !
videoconvert !
glimagesink name=video_sink sync=false force-aspect-ratio=true
```

`name=video_sink` önemlidir. Kod bu sink'i bulup Qt `VideoWidget` içine gömer.

## 13. Dosya Görevleri

- `main.cpp`: Qt ve GStreamer başlatma.
- `mainwindow.cpp/h`: Arayüz, 4 kamera grid'i, global ayar uygulama.
- `cameraconfig.h`: Kamera cihaz yolu, format, çözünürlük, FPS ve sink ayarları.
- `camerastream.cpp/h`: GStreamer pipeline oluşturma, başlatma, durdurma, bus hata yönetimi.
- `videowidget.cpp/h`: GStreamer overlay görüntüsünün basılacağı Qt widget yüzeyi.
- `CMakeLists.txt`: Qt + GStreamer build ayarları.
