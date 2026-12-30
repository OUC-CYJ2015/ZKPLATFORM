zk_collect_sources(ZKI18n_SOURCES BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(ZKI18n ${ZKI18n_SOURCES})
add_library(ZK::ZKI18n ALIAS ZKI18n)

zk_configure_target(ZKI18n)

target_compile_definitions(ZKI18n PRIVATE ZKI18N_LIB)
target_link_libraries(ZKI18n PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets)

target_include_directories(
    ZKI18n
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/SDK/Include/ZKI18n>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/ZKI18n>"
)

set(ZK_I18N_TS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/translations")
set(ZK_I18N_TS_FILES
    "${ZK_I18N_TS_DIR}/zkplatform_zh_CN.ts"
    "${ZK_I18N_TS_DIR}/zkplatform_en_US.ts"
)

find_package(Qt6 6.5 REQUIRED COMPONENTS LinguistTools)

qt_add_translation(ZK_I18N_QM_FILES ${ZK_I18N_TS_FILES}
    "${ZK_I18N_TS_DIR}/zkstandard_zh_CN.ts")
# Keep the platform button fallback separate from lupdate's source scan.
if(TARGET Qt6::qmake)
    get_target_property(_zk_qmake Qt6::qmake IMPORTED_LOCATION)
    if(EXISTS "${_zk_qmake}")
        execute_process(COMMAND "${_zk_qmake}" -query QT_INSTALL_TRANSLATIONS
            OUTPUT_VARIABLE _zk_qt_translations OUTPUT_STRIP_TRAILING_WHITESPACE)
    endif()
endif()
find_file(ZK_QTBASE_ZH_QM qtbase_zh_CN.qm
    HINTS "${_zk_qt_translations}" "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_TRANSLATIONS}"
          "${Qt6_DIR}/../../../translations" "${Qt6_DIR}/../../../../share/qt6/translations"
    NO_DEFAULT_PATH)
if(ZK_QTBASE_ZH_QM)
    configure_file("${ZK_QTBASE_ZH_QM}" "${CMAKE_CURRENT_BINARY_DIR}/qtbase_zh_CN.qm" COPYONLY)
    list(APPEND ZK_I18N_QM_FILES "${CMAKE_CURRENT_BINARY_DIR}/qtbase_zh_CN.qm")
endif()
add_custom_target(zk_i18n_qm DEPENDS ${ZK_I18N_QM_FILES})
add_dependencies(ZKI18n zk_i18n_qm)

set(ZK_I18N_QM_BASENAMES "")
foreach(_qm IN LISTS ZK_I18N_QM_FILES)
    get_filename_component(_qm_name "${_qm}" NAME)
    list(APPEND ZK_I18N_QM_BASENAMES "${_qm_name}")
endforeach()
set(ZK_I18N_QM_DIR "${CMAKE_CURRENT_BINARY_DIR}")
set(ZK_I18N_QM_BASENAMES "${ZK_I18N_QM_BASENAMES}" PARENT_SCOPE)
set(ZK_I18N_QM_DIR "${ZK_I18N_QM_DIR}" PARENT_SCOPE)

add_custom_target(
    zk_i18n_update
    COMMAND "${Qt6_LUPDATE_EXECUTABLE}"
        -locations none
        -no-obsolete
        -I "${PROJECT_SOURCE_DIR}/SDK/Include"
        "${CMAKE_SOURCE_DIR}/Platform/ZKGui"
        "${CMAKE_SOURCE_DIR}/Platform/ZKRender/RenderViewWidget.cpp"
        "${CMAKE_SOURCE_DIR}/Platform/ZKRender/DragOutline_p.h"
        "${CMAKE_SOURCE_DIR}/Platform/ZKFrame"
        "${CMAKE_SOURCE_DIR}/Public/ZKRibbon"
        -ts ${ZK_I18N_TS_FILES}
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Update zkplatform translation sources (lupdate)"
    VERBATIM
)

install(
    TARGETS ZKI18n
    EXPORT ZKPlatformTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)

install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/ZKI18n"
    FILES_MATCHING
        PATTERN "*.h"
        PATTERN "*.hpp"
)

install(
    FILES ${ZK_I18N_QM_FILES}
    DESTINATION "${CMAKE_INSTALL_DATADIR}/zkplatform/translations"
)

install(
    FILES ${ZK_I18N_QM_FILES}
    DESTINATION "${CMAKE_INSTALL_BINDIR}/translations"
)
