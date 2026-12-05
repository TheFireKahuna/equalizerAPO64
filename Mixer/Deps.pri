# Dependencies of the Windows backend: same libraries and search paths as Editor/Editor.pro.
# Common.lib (built by the solution) contains FilterEngine, the filters and the VST host.
# Dependency paths with environment variable support and fallbacks
LIBSNDFILE_INCLUDE = $$(LIBSNDFILE_INCLUDE)
isEmpty(LIBSNDFILE_INCLUDE) {
	LIBSNDFILE_INCLUDE = "F:/Git/libsndfile/build/include"
}
LIBSNDFILE_LIB = $$(LIBSNDFILE_LIB)
isEmpty(LIBSNDFILE_LIB) {
	LIBSNDFILE_LIB = "F:/Git/libsndfile/build/Release"
}

FFTW_INCLUDE = $$(FFTW_INCLUDE)
isEmpty(FFTW_INCLUDE) {
	FFTW_INCLUDE = "F:/Git/amd-fftw/include"
}

FFTW_LIB = $$(FFTW_LIB)
isEmpty(FFTW_LIB) {
	FFTW_LIB = "F:/Git/amd-fftw/build/Release"
}

MUPARSERX_INCLUDE = $$(MUPARSERX_INCLUDE)
isEmpty(MUPARSERX_INCLUDE) {
	MUPARSERX_INCLUDE = "F:/Git/amd-fftw/muparserx/parser"
}

MUPARSERX_LIB = $$(MUPARSERX_LIB)
isEmpty(MUPARSERX_LIB) {
	MUPARSERX_LIB = "F:/Git/amd-fftw/muparserx/build/Release"
}

# VST3 SDK (>= 3.7, MIT/GPLv3). Set the VST3_SDK environment variable to its root folder.
VST3_SDK = $$(VST3_SDK)
isEmpty(VST3_SDK) {
	VST3_SDK = "F:/Git/vst3sdk"
}
build_pass:CONFIG(debug, debug|release) {
	DEFINES += DEVELOPMENT=1
} else {
	DEFINES += RELEASE=1
}

INCLUDEPATH += $$VST3_SDK $$PWD/.. $$LIBSNDFILE_INCLUDE $$FFTW_INCLUDE $$MUPARSERX_INCLUDE
LIBS += user32.lib advapi32.lib version.lib ole32.lib oleaut32.lib Shlwapi.lib authz.lib crypt32.lib dbghelp.lib winmm.lib sndfile.lib libfftw3.lib avrt.lib propsys.lib uuid.lib

build_pass:CONFIG(debug, debug|release) {
	LIBS += muparserxd.lib
} else {
	LIBS += muparserx.lib
}

contains(QT_ARCH, arm64) {
	QMAKE_LIBDIR += $$LIBSNDFILE_LIB $$FFTW_LIB $$MUPARSERX_LIB
} else:contains(QT_ARCH, x86_64) {
	QMAKE_CXXFLAGS += /arch:AVX2
	QMAKE_LIBDIR += $$LIBSNDFILE_LIB $$FFTW_LIB $$MUPARSERX_LIB
} else {
	QMAKE_CXXFLAGS += /arch:AVX2
	QMAKE_LIBDIR += $$LIBSNDFILE_LIB $$FFTW_LIB $$MUPARSERX_LIB
}

# Include Common.lib
LIBS += Common.lib
contains(QT_ARCH, arm64) {
	build_pass:CONFIG(debug, debug|release) {
		QMAKE_LIBDIR += "../ARM64/Debug"

	} else {
		QMAKE_LIBDIR += "../ARM64/Release"
	}
} else:contains(QT_ARCH, x86_64) {
	build_pass:CONFIG(debug, debug|release) {
		QMAKE_LIBDIR += "../x64/Debug"

	} else {
		QMAKE_LIBDIR += "../x64/Release"
	}
} else {
	build_pass:CONFIG(debug, debug|release) {
		QMAKE_LIBDIR += "../x32/Debug"

	} else {
		QMAKE_LIBDIR += "../x32/Release"
	}
}

