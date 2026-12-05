# Equalizer APO Mixer: the one application. FL-Studio-style strips = virtual devices; the Windows backend
# runs the filter engine on them. Without Windows (or without the libraries) it builds with the demo backend.
QT += widgets
CONFIG += c++17
TEMPLATE = app
TARGET = Mixer

SOURCES += main.cpp MixerModel.cpp DeviceBackend.cpp StripWidget.cpp SlotPanel.cpp MixerWindow.cpp
HEADERS += MixerModel.h DeviceBackend.h StripWidget.h SlotPanel.h MixerWindow.h Theme.h

win32 {
	DEFINES += EAPO_WINDOWS_BACKEND
	DEFINES += _UNICODE
	DEFINES += _CRT_SECURE_NO_WARNINGS
	DEFINES += MUP_USE_WIDE_STRING

	QMAKE_LFLAGS += /STACK:32000000
	QMAKE_CXXFLAGS_RELEASE += /O2

	SOURCES += WinBackend.cpp \
		../Engine/VirtualDeviceStream.cpp \
		../helpers/MemoryHelper.cpp
	HEADERS += WinBackend.h \
		../Engine/VirtualDeviceStream.h

	include(Deps.pri)
}
