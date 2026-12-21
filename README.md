# MultiCam Studio

A Qt desktop application for viewing and recording **four V4L2 cameras at once** as a single panoramic live view. It was built for an NVIDIA Jetson Orin NX with four 616×512 cameras, and also runs on any Linux machine with V4L2 devices.

![Main window](docs/images/main-window.png)

## Features

- **4-camera panoramic view.** Four side-by-side live panels, with each panel's position chosen from a drop-down.
- **Per-camera settings.** Device path, pixel format, resolution and rotation (0/90/180/270°) for each camera.
- **Many pixel formats.** UYVY, YUYV, VYUY, NV16, GREY, Y10/Y12, Bayer RGGB/RG10/RG12 and 24/32-bit RGB variants. Raw frames are decoded with OpenCV.
- **Recording**
  - a separate MJPG `.avi` per camera, and/or
  - one stitched **panoramic** `.avi` of all four cameras,
  - pause/resume, a fixed duration (1/3/5 min) and a live `REC` clock,
  - a date/time stamp burned into every frame.
- **Video-file source** (`CameraSourceType::VideoFile`) for development without cameras, with looping and crop support.
- The recording folder is remembered between runs (`QSettings`).

![Camera settings](docs/images/camera-settings.png)

## How it works

```text
/dev/videoN ──> v4l2-ctl --stream-mmap (QProcess, raw frames on stdout)
                    │
                    ▼
           CameraStream (one per camera)
           decode (OpenCV) → rotate → timestamp
                    │                 │
                    ▼                 ▼
             VideoWidget        cv::VideoWriter (per-camera AVI)
                    │
                    ▼
     MainWindow ── panoramic frame builder ──> panoramic AVI
```

| File | Responsibility |
|------|----------------|
| `cameraconfig.h` | `CameraConfig` struct and source type (`V4L2Device`, `VideoFile`, `TestPattern`) |
| `cameramodecatalog.*` | Supported pixel formats and resolutions |
| `camerastream.*` | Capture process, frame decoding, rotation, per-camera recording |
| `camerasettingsdialog.*` | Per-camera settings dialog |
| `videowidget.*` | Aspect-ratio-preserving frame display widget |
| `mainwindow.*` | Layout, panorama ordering, recording session control |

## Requirements

- Linux with V4L2 (tested on Jetson Orin NX, JetPack / L4T R36, Ubuntu 22.04)
- Qt 5 (Core, Gui, Widgets)
- OpenCV 4 (core, imgproc, videoio)
- CMake ≥ 3.16 and a C++17 compiler
- `v4l-utils` (`v4l2-ctl` must be on `PATH`)

```bash
sudo apt update
sudo apt install -y build-essential cmake qtbase5-dev libopencv-dev v4l-utils
```

## Build & run

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
./build/bin/MultiCamStudio
```

Your user may need to be in the `video` group to open the cameras:

```bash
sudo usermod -aG video "$USER"   # then log out and back in
```

Check your cameras with:

```bash
v4l2-ctl --list-devices
v4l2-ctl -d /dev/video0 --list-formats-ext
```

## Documentation (Turkish)

- [docs/LINUX_V4L2_JETSON.md](docs/LINUX_V4L2_JETSON.md): Jetson / V4L2 setup, GStreamer test pipelines and common errors
- [docs/MultiCamStudio_Kod_Aciklama_Rehberi.docx](docs/MultiCamStudio_Kod_Aciklama_Rehberi.docx): a class-by-class code walkthrough

## Related

- [multi-camera-shm](https://github.com/smihc0671/multi-camera-shm): a writer/reader pipeline that moves the same four camera streams through a System V shared-memory ring buffer.

## License

Released under the [MIT License](LICENSE).
