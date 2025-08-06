QT += core widgets network

CONFIG += c++17
CONFIG += console

TARGET = DPSCalculator
TEMPLATE = app

# 源文件
SOURCES += \
    main.cpp \
    PacketCapturer.cpp \
    MainWindow.cpp \
    protobufdecoder.cpp \
    uptool.cpp

# 头文件
HEADERS += \
    PacketCapturer.h \
    MainWindow.h \
    protobufdecoder.h \
    uptool.h

# vcpkg路径配置
VCPKG_ROOT = F:/vcpkg/vcpkg-master/installed/x64-windows

# Windows MSVC配置
win32:*-msvc* {
    # 解决编码问题
    CONFIG += utf8_source
    QMAKE_CXXFLAGS += /utf-8
    QMAKE_CFLAGS += /utf-8

    # 设置输出编码
    DEFINES += _CRT_SECURE_NO_WARNINGS
    DEFINES += UNICODE _UNICODE

    # 包含路径
    INCLUDEPATH += $$VCPKG_ROOT/include

    # 预处理器定义
    DEFINES += WIN32_LEAN_AND_MEAN
    DEFINES += NOMINMAX
    DEFINES += WPCAP
    DEFINES += HAVE_REMOTE

    # MSVC编译器标志
    QMAKE_CXXFLAGS += /W3
    QMAKE_CXXFLAGS += /wd4996          # 禁用deprecated警告
    QMAKE_CXXFLAGS += /wd4267          # 禁用size_t转换警告
    QMAKE_CXXFLAGS += /wd4244          # 禁用类型转换警告
    QMAKE_CXXFLAGS += /wd4819          # 禁用字符编码警告

    # 链接器标志
    QMAKE_LFLAGS += /SUBSYSTEM:CONSOLE
    QMAKE_LFLAGS += /NODEFAULTLIB:LIBCMT

    # 强制Release运行时库
    CONFIG(debug, debug|release) {
        # 在message中使用英文避免乱码
        message("Debug mode - using Release runtime library")
        QMAKE_CXXFLAGS_DEBUG -= -MDd
        QMAKE_CXXFLAGS_DEBUG += -MD
        QMAKE_CFLAGS_DEBUG -= -MDd
        QMAKE_CFLAGS_DEBUG += -MD
        QMAKE_LFLAGS_DEBUG += /NODEFAULTLIB:MSVCRTD
        QMAKE_LFLAGS_DEBUG += /NODEFAULTLIB:LIBCMTD
        DESTDIR = debug
        DEFINES += DEBUG_BUILD
    } else {
        message("Release mode")
        DESTDIR = release
        DEFINES += RELEASE_BUILD
    }

    # 库路径
    LIBS += -L\"$$VCPKG_ROOT/lib\"

    # PcapPlusPlus库
    LIBS += \"$$VCPKG_ROOT/lib/Pcap++.lib\"
    LIBS += \"$$VCPKG_ROOT/lib/Packet++.lib\"
    LIBS += \"$$VCPKG_ROOT/lib/Common++.lib\"

    LIBS += \"$$VCPKG_ROOT/lib/zstd.lib\"
    # WinPcap库
    LIBS += \"$$VCPKG_ROOT/lib/wpcap.lib\"
    LIBS += \"$$VCPKG_ROOT/lib/Packet.lib\"

    # Windows系统库
    LIBS += -lws2_32 -liphlpapi -lole32 -loleaut32 -luuid -ladvapi32

    # 使用英文message避免输出乱码
    message("Using vcpkg libraries from: $$VCPKG_ROOT/lib")
    message("PcapPlusPlus libraries configured")
    message("WinPcap libraries configured")
}

# Windows通用设置
win32 {
    # 需要管理员权限
    QMAKE_LFLAGS += /MANIFESTUAC:\"level=\'requireAdministrator\' uiAccess=\'false\'\"

    # 版本信息
    VERSION = 2.1.0
    QMAKE_TARGET_DESCRIPTION = "Star Resonance DPS Calculator"
    QMAKE_TARGET_COPYRIGHT = "Copyright (C) 2025"
}

# 清理规则
QMAKE_CLEAN += $$DESTDIR/*

# 使用英文message
message("Project configuration completed successfully")

FORMS += \
    uptool.ui
