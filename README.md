# video player

## 项目结构

```
SinglePlayer/
├── CMakeLists.txt
├── main.cpp
│
├── core/
│   ├── PlayerCore.h
│   ├── PlayerCore.cpp
│   ├── Demuxer.h
│   ├── Demuxer.cpp
│   ├── VideoDecoder.h
│   ├── VideoDecoder.cpp
│   ├── AudioDecoder.h
│   ├── AudioDecoder.cpp
│   ├── AudioOutput.h
│   ├── AudioOutput.cpp
│   ├── AVSync.h
│   ├── AVSync.cpp
│   ├── PacketQueue.h
│   ├── PacketQueue.cpp
│   ├── FrameQueue.h
│   ├── FrameQueue.cpp
│
├── renderer/
│   ├── VideoRenderer.h
│   └── VideoRenderer.cpp
│
├── ui/
│   ├── SingleVideoPlayer.h
│   ├── SingleVideoPlayer.cpp
│   ├── SingleVideoPlayer.ui
│   ├── VideoPanel.h
│   └── VideoPanel.cpp
│
└── utils/
    └── Logger.h
```
