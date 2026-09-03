cmake_minimum_required(VERSION 3.19)
project(VideoPlayer LANGUAGES CXX)

# ---------- Qt6 配置 ----------
find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core Widgets OpenGLWidgets Gui Multimedia
)
find_package(OpenGL REQUIRED)
qt_standard_project_setup()

# ---------- FFmpeg 配置 ----------
set(FFMPEG_ROOT "D:/Program Files/ffmpeg-n6.0-latest-win64")

set(FFMPEG_INCLUDE_DIR "${FFMPEG_ROOT}/include")
set(FFMPEG_LIB_DIR     "${FFMPEG_ROOT}/lib")
set(FFMPEG_BIN_DIR     "${FFMPEG_ROOT}/bin")

set(FFMPEG_LIBRARIES
    "${FFMPEG_LIB_DIR}/libavformat.dll.a"
    "${FFMPEG_LIB_DIR}/libavcodec.dll.a"
    "${FFMPEG_LIB_DIR}/libswresample.dll.a"
    "${FFMPEG_LIB_DIR}/libswscale.dll.a"
    "${FFMPEG_LIB_DIR}/libavutil.dll.a"
)

set(FFMPEG_DLLS
    "${FFMPEG_BIN_DIR}/avformat-60.dll"
    "${FFMPEG_BIN_DIR}/avcodec-60.dll"
    "${FFMPEG_BIN_DIR}/swresample-4.dll"
    "${FFMPEG_BIN_DIR}/swscale-7.dll"
    "${FFMPEG_BIN_DIR}/avutil-58.dll"
)

# ---------- 源文件 ----------
set(SOURCES
    main.cpp

    core/PlayerCore.cpp
    core/Demuxer.cpp
    core/VideoDecoder.cpp
    core/AudioDecoder.cpp
    core/AudioOutput.cpp
    core/AVSync.cpp
    core/PacketQueue.cpp
    core/FrameQueue.cpp

    renderer/VideoRenderer.cpp

    ui/SingleVideoPlayer.cpp
    ui/VideoPanel.cpp
    ui/launcherwindow.cpp
    ui/MultiVideoPlayer.cpp
)

set(HEADERS
    core/PlayerCore.h
    core/Demuxer.h
    core/VideoDecoder.h
    core/AudioDecoder.h
    core/AudioOutput.h
    core/AVSync.h
    core/PacketQueue.h
    core/FrameQueue.h

    renderer/VideoRenderer.h

    ui/SingleVideoPlayer.h
    ui/VideoPanel.h
    ui/launcherwindow.h
    ui/MultiVideoPlayer.h

    utils/Logger.h
)

set(CMAKE_AUTORCC ON)

# ---------- 可执行文件 ----------
qt_add_executable(VideoPlayer
    WIN32 MACOSX_BUNDLE
    ${SOURCES}
    ${HEADERS}
    ui/SingleVideoPlayer.ui
    ui/VideoPanel.ui
    ui/launcherwindow.ui
    ui/MultiVideoPlayer.ui
    icons.qrc
)

target_include_directories(VideoPlayer PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${FFMPEG_INCLUDE_DIR}
)

target_link_libraries(VideoPlayer PRIVATE
    ${FFMPEG_LIBRARIES}
    Qt::Core
    Qt::Widgets
    Qt::OpenGLWidgets
    Qt::Gui
    Qt::Multimedia
    OpenGL::GL
)

if(WIN32)
    target_sources(VideoPlayer PRIVATE resources/app.rc)
endif()

# ---------- 拷贝 FFmpeg DLL ----------
foreach(dll ${FFMPEG_DLLS})
    add_custom_command(TARGET VideoPlayer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${dll}"
            $<TARGET_FILE_DIR:VideoPlayer>
        COMMENT "Copying ${dll}"
    )
endforeach()

install(TARGETS VideoPlayer
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

install(FILES ${FFMPEG_DLLS} DESTINATION ${CMAKE_INSTALL_BINDIR})

qt_generate_deploy_app_script(
    TARGET VideoPlayer
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})