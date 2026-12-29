!equals(QT_MAJOR_VERSION, 6): error("AnyCPC requires Qt 6. Use qmake6 or select a Qt 6 kit in Qt Creator.")

QT += widgets network
TARGET = anycpc

CONFIG += \
    c++17 \
    link_pkgconfig \
    resources_big

linux:gcc:!clang:!no_lto {
    !contains(QMAKE_CXXFLAGS_RELEASE, -flto.*): QMAKE_CXXFLAGS_RELEASE += -flto=auto
    !contains(QMAKE_LFLAGS_RELEASE, -flto.*): QMAKE_LFLAGS_RELEASE += -flto=auto

    # The two-pass resource compiler needs a regular object file.
    isEmpty(RCC_CXX): RCC_CXX = $$QMAKE_CXX $(CXXFLAGS) -fno-lto
}

!system($$pkgConfigExecutable() --atleast-version=1.21.0 openal): error("AnyCPC requires OpenAL Soft 1.21.0 or later.")

DEFINES += GL_GLEXT_PROTOTYPES

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

INCLUDEPATH += \
    src \
    src/core/include \
    src/io \
    src/gdb \
    src/qt \
    src/qt/display

SOURCES += \
    src/gdb/RspSession.cpp \
    src/gdb/GdbTcpServer.cpp \
    src/qt/ApplicationSettings.cpp \
    src/qt/ByteDumpView.cpp \
    src/qt/display/CpcDisplayRenderer.cpp \
    src/qt/display/CpcDisplayWindow.cpp \
    src/qt/display/CpcFrameExchange.cpp \
    src/qt/DiscDumpModel.cpp \
    src/qt/DiscDumpView.cpp \
    src/qt/DisassemblyMarkerDelegate.cpp \
    src/qt/DisassemblyModel.cpp \
    src/qt/DisassemblyView.cpp \
    src/qt/EmulationSpeedDialog.cpp \
    src/qt/EmulationThread.cpp \
    src/qt/GdbController.cpp \
    src/qt/HexInputDialog.cpp \
    src/qt/HexValueEdit.cpp \
    src/qt/HexdumpModel.cpp \
    src/qt/HexdumpView.cpp \
    src/qt/KeyboardMapping.cpp \
    src/qt/KeyboardMappingDialog.cpp \
    src/qt/JoystickConfigurationDialog.cpp \
    src/qt/MainWindow.cpp \
    src/qt/MonitorSettingsDialog.cpp \
    src/qt/RomSettingsDialog.cpp \
    src/io/MemoryReader.cpp \
    src/qt/StackModel.cpp \
    src/qt/StackView.cpp \
    src/qt/DebuggerWindow.cpp \
    src/qt/AnyCPC.cpp \
    src/core/src/CPC.cpp \
    src/core/src/CPCBinary.cpp \
    src/core/src/CPCSnapshot.cpp \
    src/core/src/CRTC.cpp \
    src/core/src/DSK.cpp \
    src/core/src/DataReader.cpp \
    src/core/src/Debugger.cpp \
    src/core/src/Exception.cpp \
    src/core/src/FDC.cpp \
    src/core/src/GateArray.cpp \
    src/core/src/Interface.cpp \
    src/core/src/Keyboard.cpp \
    src/core/src/Memory.cpp \
    src/core/src/PPI8255.cpp \
    src/core/src/PSG8912.cpp \
    src/core/src/Printer.cpp \
    src/core/src/SoundController.cpp \
    src/core/src/Tape.cpp \
    src/core/src/VDU.cpp \
    src/core/src/Z80.cpp \
    src/core/src/Z80Execute.cpp \
    src/core/src/Z80ExecuteCB.cpp \
    src/core/src/Z80ExecuteED.cpp \
    src/core/src/Z80ExecuteID.cpp \
    src/core/src/Z80ExecuteIDCB.cpp \
    src/qt/display/Shader.cpp \
    src/qt/display/Texture.cpp \
    src/qt/display/VBO.cpp \
    src/qt/main.cpp \
    src/io/FileReader.cpp \
    src/qt/Resources.cpp \
    src/io/ZipReader.cpp

contains(CONFIG, vdu_phosphor_test) {
    TARGET = anycpc-vdu-phosphor-test
    SOURCES -= src/qt/main.cpp
    SOURCES += tests/vdu_phosphor.cpp
    QMAKE_CXXFLAGS += -fno-access-control
}

contains(CONFIG, qt_debug_test) {
    TARGET = anycpc-qt-debug-test
    SOURCES -= src/qt/main.cpp
    SOURCES += tests/qt_debug.cpp
}

HEADERS += \
    src/gdb/RspSession.hpp \
    src/gdb/GdbTcpServer.hpp \
    src/AnyCPCVersion.hpp \
    src/qt/ApplicationSettings.hpp \
    src/qt/ByteDumpView.hpp \
    src/qt/CommandQueue.hpp \
    src/qt/display/CpcDisplayRenderer.hpp \
    src/qt/display/CpcDisplayWindow.hpp \
    src/qt/display/CpcFrameExchange.hpp \
    src/qt/CpcInputQueue.hpp \
    src/qt/DiscDumpModel.hpp \
    src/qt/DiscDumpView.hpp \
    src/qt/DisassemblyMarkerDelegate.hpp \
    src/qt/DisassemblyModel.hpp \
    src/qt/DisassemblyView.hpp \
    src/qt/EmulationCommands.hpp \
    src/qt/EmulationRuntimeStatus.hpp \
    src/qt/EmulationSpeedDialog.hpp \
    src/qt/EmulationThread.hpp \
    src/qt/EmulationTypes.hpp \
    src/qt/EmulationUiState.hpp \
    src/qt/GdbController.hpp \
    src/qt/HexInputDialog.hpp \
    src/qt/HexValueEdit.hpp \
    src/qt/HexdumpModel.hpp \
    src/qt/HexdumpView.hpp \
    src/qt/KeyboardMapping.hpp \
    src/qt/KeyboardMappingDialog.hpp \
    src/qt/JoystickConfiguration.hpp \
    src/qt/JoystickConfigurationDialog.hpp \
    src/qt/MainWindow.hpp \
    src/qt/MediaSource.hpp \
    src/qt/MonitorSettingsDialog.hpp \
    src/qt/NoHoverItemDelegate.hpp \
    src/qt/RomSettingsDialog.hpp \
    src/qt/RomSource.hpp \
    src/qt/StackModel.hpp \
    src/qt/StackView.hpp \
    src/qt/DebuggerWindow.hpp \
    src/qt/DebuggerInstructionResult.hpp \
    src/qt/MessageBoxRequest.hpp \
    src/qt/AnyCPC.hpp \
    src/core/include/CPC.hpp \
    src/core/include/CpcDebug.hpp \
    src/core/include/CRTC.hpp \
    src/core/include/DSK.hpp \
    src/core/include/DataReader.hpp \
    src/core/include/Debugger.hpp \
    src/core/include/DebuggerDisassemblySettings.hpp \
    src/core/include/DebuggerDiscView.hpp \
    src/core/include/DebuggerMemoryView.hpp \
    src/core/include/DebuggerSnapshot.hpp \
    src/core/include/Exception.hpp \
    src/core/include/FDC.hpp \
    src/core/include/GateArray.hpp \
    src/core/include/Interface.hpp \
    src/core/include/Keyboard.hpp \
    src/core/include/Memory.hpp \
    src/core/include/PPI8255.hpp \
    src/core/include/PSG8912.hpp \
    src/core/include/Printer.hpp \
    src/core/include/SoundController.hpp \
    src/core/include/Tape.hpp \
    src/core/include/CpcClock.hpp \
    src/core/include/Types.hpp \
    src/core/include/VDU.hpp \
    src/core/include/Z80.hpp \
    src/qt/display/Shader.hpp \
    src/qt/display/Texture.hpp \
    src/qt/display/VBO.hpp \
    src/io/FileReader.hpp \
    src/io/MemoryReader.hpp \
    src/qt/Resources.hpp \
    src/io/ZipReader.hpp

FORMS += \
    src/qt/MainWindow.ui

PKGCONFIG += \
    sdl2 \
    gl \
    openal \
    zlib

# Default rules for deployment.
linux:!android {
    isEmpty(PREFIX): PREFIX = /usr/local
    isEmpty(DATADIR): DATADIR = $$PREFIX/share

    target.path = $$PREFIX/bin
    desktop_entry.files = packaging/linux/anycpc.desktop
    desktop_entry.path = $$DATADIR/applications
    desktop_icon.files = packaging/linux/anycpc.svg
    desktop_icon.path = $$DATADIR/icons/hicolor/scalable/apps
    INSTALLS += desktop_entry desktop_icon
} else:qnx {
    target.path = /tmp/$${TARGET}/bin
} else:unix:!android {
    target.path = /opt/$${TARGET}/bin
}
!isEmpty(target.path): INSTALLS += target

RESOURCES += \
    resources.qrc
