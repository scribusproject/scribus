# This directory holds the bundled zip.h, which would hide libzip's <zip.h>
if (HAVE_LIBZIP)
	set(CMAKE_INCLUDE_CURRENT_DIR OFF)
endif()

include_directories(
${CMAKE_SOURCE_DIR}
${CMAKE_SOURCE_DIR}/scribus
${ZLIB_INCLUDE_DIR}
)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${CMAKE_CXX_FLAGS_FPIC}")

set(SCRIBUS_ZIP_LIB_SOURCES
	scribus_zip.cpp
)
# The bundled zip code is only needed without libzip
if (NOT HAVE_LIBZIP)
	list(APPEND SCRIBUS_ZIP_LIB_SOURCES
		unzip.cpp
		zip.cpp
		zipglobal.cpp
	)
endif()

set(SCRIBUS_ZIP_LIB "scribus_zip_lib")
add_library(${SCRIBUS_ZIP_LIB} STATIC ${SCRIBUS_ZIP_LIB_SOURCES})
set_target_properties(${SCRIBUS_ZIP_LIB}
	PROPERTIES
	COMPILE_FLAGS -DCOMPILE_SCRIBUS_MAIN_APP
	)

if (HAVE_LIBZIP)
	target_link_libraries(${SCRIBUS_ZIP_LIB} PUBLIC ${LIBZIP_TARGET})
endif()
