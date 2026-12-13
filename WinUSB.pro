QT += widgets concurrent
TEMPLATE = app
TARGET = WinUSB
CONFIG += c++17
!macx: error("WinUSB richiede macOS")
SOURCES += main.cpp media.cpp
HEADERS += media.h design.h
LIBS += -framework IOKit -framework CoreFoundation
QMAKE_INFO_PLIST = Info.plist
ICON = WinUSB.icns
