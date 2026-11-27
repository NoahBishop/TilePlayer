# TilePlayer

A simple video player built with Qt6, FFmpeg, and OpenGL. Supports single and multi-video playback with several layout modes.

![SharedScreenshot.jpg](https://files.seeusercontent.com/2026/11/27/Zcv4/SharedScreenshot.jpg)

## Features

- Single video playback window
- Multi-video playback window with configurable layouts:
  - 2x2 grid
  - 1x3 columns
  - 1x4 columns
  - Main view left + sidebar right
  - Main view right + sidebar left
- Open individual video files or a folder of videos
- Fullscreen toggle
- Audio playback

## Dependencies

- Qt6 (>= 6.5) with modules: Core, Widgets, OpenGLWidgets, Gui, Multimedia
- FFmpeg (6.0 or compatible) development libraries and DLLs
- OpenGL
- CMake

## Building

1. **Set FFmpeg path**  
   Edit `CMakeLists.txt` and change `FFMPEG_ROOT` to your local FFmpeg installation directory.

2. **Configure with CMake**  

        "cmkae --build ./build/Desktop_Qt_6_11_2_MinGW_64_bit_Release --target all"

3. **Run**  
   The executable `VideoPlayer` will be located in the build output directory. FFmpeg DLLs are automatically copied next to the binary on Windows.

## Usage

Launch the application. A launcher window appears with buttons:

- **Single Player** – opens a window with one video panel.
- **Multi Player** – opens a window with multiple panels. Use the toolbar/menu to switch layout modes.
- Use the **Open Video** action to select a video file, or **Open Folder** to load all videos from a folder.
- In multi-player mode, right‑click a panel to open a video for that specific panel.

## Notes

- The project is kept simple and may lack error handling or advanced features.
- FFmpeg library names and DLL versions are configured for FFmpeg 6.0 (`avformat-60`, `avcodec-60`, etc.). Adjust if you use a different version.
- On non‑Windows platforms, you may need to adapt the FFmpeg library linking and DLL copying logic.
- No installation step is provided; run the binary directly from the build directory.
