QT += core gui widgets opengl concurrent printsupport network xml
TEMPLATE = app
TARGET = lc_align_test
CONFIG += console c++17
CONFIG -= app_bundle

INCLUDEPATH += ../common

SOURCES += \
	lc_align_test.cpp \
	../common/lc_align.cpp \
	../common/lc_partconnection.cpp

HEADERS += \
	../common/lc_align.h \
	../common/lc_partconnection.h \
	../common/lc_math.h \
	../common/lc_mesh.h
