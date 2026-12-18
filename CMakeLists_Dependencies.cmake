##############################################################################################################
########## Find Dependencies                                                                        ##########

#<<PoDoFo for AI PDF import
option(WITH_PODOFO "Enable support for PDF embedded in AI" ON)
if (WITH_PODOFO)
	find_package(LIBPODOFO QUIET 0.9.0)
	if (LIBPODOFO_FOUND)
		message(STATUS "PoDoFo Found OK, Version: " ${LIBPODOFO_VERSION})
		set(HAVE_PODOFO ON)
		if(LIBPODOFO_VERSION VERSION_GREATER_EQUAL "0.10.0")
			if (CMAKE_CXX_STANDARD LESS 17)
				message(STATUS "C++17 is the minimum C++ standard since podofo 0.10.0")
				message(STATUS "Enabling C++17 compiler features")
				set(CMAKE_CXX_STANDARD 17)
			endif()
		endif()
	else()
		message("PoDoFo NOT found - Disabling support for PDF embedded in AI")
	endif()
endif()
#>>PoDoFo for AI PDF import

#<<Poppler for PDF import
find_package(poppler REQUIRED)
if (poppler_FOUND)
	set(HAVE_POPPLER ON)
	message(STATUS "Found poppler")
	message(STATUS "Found poppler libs: ${poppler_LIBRARY}")
	message(STATUS "Found poppler includes: ${poppler_INCLUDE_DIR}")
	if (poppler_VERSION VERSION_GREATER_EQUAL 24.05.0)
		message(STATUS "Poppler Version:" ${poppler_VERSION})
		if (CMAKE_CXX_STANDARD LESS 20)
			message(STATUS "C++20 is the minimum C++ standard since poppler 24.05.0")
			message(STATUS "Enabling C++20 compiler features")
			set(CMAKE_CXX_STANDARD 20)
		endif()
	elseif (poppler_VERSION VERSION_GREATER_EQUAL 22.01.0)
		message(STATUS "Poppler Version:" ${poppler_VERSION})
		if (CMAKE_CXX_STANDARD LESS 17)
			message(STATUS "C++17 is the minimum C++ standard since poppler 22.01.0")
			message(STATUS "Enabling C++17 compiler features")
			set(CMAKE_CXX_STANDARD 17)
		endif()
	endif()
else()
	message(FATAL_ERROR "Could not find poppler library")
endif()
#>>Poppler for PDF import

#<< OpenSceneGraph for 3D PDF Annocations
if (WANT_NOOSG)
	message("Building without 3D Extension")
else()
	find_package(OSG)
	if(OSG_FOUND)
		message("OSG found OK")
		set(HAVE_OSG ON)
		find_package(OpenGL)
		include(CheckFunctionExists)
		CHECK_FUNCTION_EXISTS(memrchr HAVE_MEMRCHR)
	else()
		message("No OSG found, building without 3D Extension")
	endif()
endif()
#>> OpenSceneGraph for 3D PDF Annocations

#<< Qt
set(CMAKE_PREFIX_PATH "${QT_PREFIX}/lib/cmake")
set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(QT_MIN_VERSION "6.5.0")

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core)
add_definitions(${Qt6Core_DEFINITIONS})
include_directories(${Qt6Core_INCLUDE_DIRS})

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Concurrent)
include_directories(${Qt6Concurrent_INCLUDE_DIRS})
add_definitions(${Qt6Concurrent_DEFINITIONS})

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core5Compat)
include_directories(${Qt6Core5Compat_INCLUDE_DIRS})
add_definitions(${Qt6Core5Compat_DEFINITIONS})

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Gui)
include_directories(${Qt6Gui_INCLUDE_DIRS})
add_definitions(${Qt6Gui_DEFINITIONS})

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Widgets)
include_directories(${Qt6Widgets_INCLUDE_DIRS})
add_definitions(${Qt6Widgets_DEFINITIONS})

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Network)
include_directories(${Qt6Network_INCLUDE_DIRS})
add_definitions(${Qt6Network_DEFINITIONS})

if (HAVE_OSG)
	find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS OpenGL)
	include_directories(${Qt6OpenGL_INCLUDE_DIRS})
	add_definitions(${Qt6OpenGL_DEFINITIONS})

	find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS OpenGLWidgets)
	include_directories(${Qt6OpenGLWidgets_INCLUDE_DIRS})
	add_definitions(${Qt6OpenGLWidgets_DEFINITIONS})
endif()

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS PrintSupport)
include_directories(${Qt6PrintSupport_INCLUDE_DIRS})
add_definitions(${Qt6PrintSupport_DEFINITIONS})

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Xml)
include_directories(${Qt6Xml_INCLUDE_DIRS})
add_definitions(${Qt6Xml_DEFINITIONS})

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS LinguistTools)
include_directories(${Qt6LinguistTools_INCLUDE_DIRS})
add_definitions(${Qt6LinguistTools_DEFINITIONS})

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Svg)
include_directories(${Qt6Svg_INCLUDE_DIRS})
add_definitions(${Qt6Svg_DEFINITIONS})

if (WITH_TESTS)
	find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Test)
endif()

message(STATUS "Qt Version Found: ${Qt6Widgets_VERSION}")
set(QT_VERSION_MAJOR 6)

#<<PNG
if (WIN32)
	# On win32 we can use Qt's zlib and libpng, so we use some
	# custom cmake includes. This permits us to honour the
	# USE_QT_ZLIB_PNGLIB flag if passed.
	set(PNG_DIR ${CMAKE_MODULE_PATH})
	set(ZLIB_DIR ${CMAKE_MODULE_PATH})
endif()
#>> PNG
#<< ZLIB
find_package(ZLIB REQUIRED)
if (ZLIB_FOUND)
	message("ZLIB Library Found OK")
	set(HAVE_LIBZ ON)
endif()
#>> ZLIB

#<< LIBZIP for ZIP based formats (ODT, DOCX, IDML, XPS...)
# Without libzip, the bundled zip code in scribus/third_party/zip is used.
option(WITH_LIBZIP "Use libzip for ZIP archives when it is available" ON)
if (WITH_LIBZIP)
	# pkg-config first: some distributions ship a libzip CMake package that
	# refers to command line tools which are not installed
	find_package(PkgConfig QUIET)
	if (PKG_CONFIG_FOUND)
		pkg_check_modules(LIBZIP GLOBAL IMPORTED_TARGET libzip>=1.0)
	endif()
	if (LIBZIP_FOUND)
		set(LIBZIP_TARGET PkgConfig::LIBZIP)
	else()
		find_package(libzip 1.0 CONFIG QUIET)
		if (libzip_FOUND)
			set(LIBZIP_TARGET libzip::zip)
		endif()
	endif()
endif()
if (LIBZIP_TARGET)
	message("libzip Library Found OK")
	set(HAVE_LIBZIP ON)
else()
	message("libzip NOT found or turned off - using the bundled zip code")
endif()
#>> LIBZIP

#<< JPEG, PNG, TIFF
find_package(JPEG REQUIRED)
if (JPEG_FOUND)
	message("JPEG Library Found OK")
endif()

find_package(PNG 1.6 REQUIRED)
if (PNG_FOUND)
	message("PNG Library Found OK")
endif()

find_package(TIFF REQUIRED)
if (TIFF_FOUND)
	message("TIFF Library Found OK")
	set(HAVE_TIFF ON)
else()
	message(FATAL_ERROR "Could not find the TIFF Library")
endif()
#<< JPEG, TIFF

#<< PYTHON
message("Python 3.x Selected")
find_package (Python3 REQUIRED COMPONENTS Interpreter Development)
if (Python3_Development_FOUND)
	message("Python 3.x Library Found OK (Version ${Python3_VERSION})")
	message("Interpreter: ${Python3_EXECUTABLE}")
	message("Include directories: ${Python3_INCLUDE_DIRS}")
	message("Library directories: ${Python3_LIBRARY_DIRS}")
	message("Runtime library directories: ${Python3_RUNTIME_LIBRARY_DIRS}")
	set(HAVE_PYTHON ON)
endif()
#>> PYTHON

#<< FreeType2
find_package(Freetype REQUIRED)
if (FREETYPE_FOUND)
	message(STATUS "FreeType2 Library Found OK")
else()
	message(FATAL_ERROR "No Freetype Found")
endif()
#>> FreeType2

set(cairo_DIR ${CMAKE_MODULE_PATH})
find_package(cairo REQUIRED)
if(cairo_FOUND)
	set(HAVE_CAIRO ON)
	message("cairo Library found OK")
else()
	message(FATAL_ERROR "No cairo library found")
endif()
#>>Render Library

#<<CUPS
if(NOT WIN32 AND NOT HAIKU)
	find_package(Cups REQUIRED)
	if(CUPS_FOUND)
		set(HAVE_CUPS ON)
		message("CUPS Library Found OK")
	endif()
else()
	# Windows doesn't use CUPS
	set(CUPS_INCLUDE_DIR)
endif()
#>>CUPS

#<<LibXML2
find_package(LibXml2 2.6.0 REQUIRED)
if(LIBXML2_FOUND)
	set(HAVE_XML ON)
	message("LIBXML2 Library Found OK")
endif()
#>>LibXML2

#<<LIBHEIF
find_package(HEIF)
if(HEIF_FOUND)
	set(HAVE_HEIF ON)
	message("libheif Library Found OK")
else()
	message("Could not find the libheif Library")
endif()
#>>LIBHEIF

#<<JPEG XL
find_package(JXL)
if(JXL_FOUND)
	set(HAVE_JXL ON)
	message("JPEG XL Library Found OK")
else()
	message("Could not find the JPEG XL Library")
endif()
#>>JPEG XL

#<<LittleCMS
set(LCMS_DIR ${CMAKE_MODULE_PATH})
find_package(LCMS2 REQUIRED)
if(LCMS2_FOUND)
	set(HAVE_LCMS2 ON)
	message("LittleCMS-2 Library Found OK")
else()
	message(FATAL_ERROR "Could not find the LittleCMS 2 Library")
endif()
#>>LittleCMS

#<<FontConfig
if(NOT WIN32)
	find_package(Fontconfig REQUIRED)
	if(Fontconfig_FOUND)
		message("FontConfig Found OK")
		set(HAVE_FONTCONFIG ON)
	endif()
endif()
#>>FontConfig

#<<HUNSPELL for Spelling support
find_package(hunspell 1.6 QUIET REQUIRED)
if (hunspell_FOUND)
	message("hunspell Found OK ${hunspell_VERSION}")
	set(HAVE_HUNSPELL ON)
	set(HUNSPELL_VERSION ${hunspell_VERSION})
else()
	message("hunspell or its developer libraries NOT found - Disabling support for spell checking")
endif()
#>>HUNSPELL for Spelling support

#<<HYPHEN for Hyphenation support
# Bundled hyphen is used by default on platforms where we ship self-contained
# application bundles (macOS, Windows).
if(APPLE OR WIN32)
	set(WITH_HYPHEN_DEFAULT OFF)
else()
	set(WITH_HYPHEN_DEFAULT ON)
endif()
option(WITH_HYPHEN "Enable support for system libhyphen" ${WITH_HYPHEN_DEFAULT})
if (WITH_HYPHEN)
	find_package(HYPHEN)
	if (HYPHEN_FOUND)
		if (HYPHEN_VERSION AND HYPHEN_VERSION VERSION_LESS "2.8.10")
			message(STATUS "Hyphen ${HYPHEN_VERSION} is too old - Using bundled hyphen")
			set(HYPHEN_FOUND FALSE)
		else()
			message(STATUS "Hyphen Found OK")
			set(HAVE_HYPHEN ON)
		endif()
	else()
		message(STATUS "Hyphen NOT found - Using bundled hyphen")
	endif()
endif()
#>>HYPHEN for Hyphenation support



#<<Boost for 2Geom Tools
option(WITH_BOOST "Enable support for Boost based enhancements" ON)
if (WITH_BOOST)
	if (POLICY CMP0167)
		cmake_policy(SET CMP0167 NEW)
		find_package(Boost)
	endif()
	if ((NOT Boost_FOUND) AND (POLICY CMP0167))
		cmake_policy(SET CMP0167 OLD)
		find_package(Boost)
	endif()
	if (Boost_FOUND)
		message("Boost Library Found OK")
		set(HAVE_BOOST ON)
	else()
		message("Boost: NOT FOUND, not building 2geomtools")
	endif()
endif()
#>>Boost for 2Geom Tools

#<< GraphicsMagick for image import
if (WANT_GRAPHICSMAGICK)
	set(GMAGICK_DIR ${CMAKE_MODULE_PATH})
	pkg_check_modules(GMAGICK GraphicsMagick)
	# find_package(GMAGICK)
	if(GMAGICK_FOUND)
		message(" GraphicsMagick Found OK")
	else()
		message(" GraphicsMagick NOT found! Building without additional image format support!")
	endif()
else()
	message("Building without GraphicsMagick (use -DWANT_GRAPHICSMAGICK=1 to enable)")
endif()
#>> GraphicsMagick for image import



# librevenge for MsPub import
pkg_check_modules(LIBREVENGE librevenge-0.0)
if (LIBREVENGE_FOUND)
	pkg_check_modules(LIBREVENGE_STREAM librevenge-stream-0.0)
	if (LIBREVENGE_STREAM_FOUND)
		pkg_check_modules(LIBREVENGE_GENERATORS librevenge-generators-0.0)
		if (LIBREVENGE_GENERATORS_FOUND)
			set(HAVE_REVENGE ON)
		endif()
	endif()
endif()

# CTL support
pkg_check_modules(HARFBUZZ REQUIRED harfbuzz>=1.0.5 harfbuzz-icu)
if (HARFBUZZ_FOUND)
	message("Harfbuzz library Found OK")
endif()
pkg_check_modules(ICU REQUIRED icu-uc)

# OpenType subsetting support
pkg_check_modules(HARFBUZZ_SUBSET harfbuzz-subset>=2.4.0)
if (HARFBUZZ_SUBSET_FOUND)
	message("Harfbuzz subset library Found OK")
	set (HAVE_HARFBUZZ_SUBSET ON)
endif()

# OpenType subsetting support
pkg_check_modules(HARFBUZZ_VECTOR harfbuzz-vector>=14.0)
if (HARFBUZZ_VECTOR_FOUND)
	message("Harfbuzz vector library Found OK")
	set (HAVE_HARFBUZZ_VECTOR ON)
endif()

#if(WANT_QTADS)
set(HAVE_QTADS ON)
#endif()
