TARGET = zayapp
TEMPLATE = app

QT_ENABLE_GRAPHICS = ok #ok #no
QT_ADD_PLUGINS_FIREBASE = no #ok #no
QT_PACKAGE_RPATH = no #ok #no

!include(../../Boss2D/project/boss2d.pri) {
    error("Couldn't find the boss2d.pri file...")
}

CONFIG += c++17
win32:LIBS += -lcrypt32
QT -= bluetooth
wasm{
    QT_WASM_INITIAL_MEMORY = 128MB
    CONFIG(release, debug|release){
        QMAKE_CFLAGS_RELEASE -= -O2
        QMAKE_CFLAGS_RELEASE += -O3
        QMAKE_CXXFLAGS_RELEASE -= -O2
        QMAKE_CXXFLAGS_RELEASE += -O3
        QMAKE_LFLAGS_RELEASE -= -O2
        QMAKE_LFLAGS_RELEASE += -O3
    }
    QMAKE_LFLAGS += -sASYNCIFY=1 -lidbfs.js
}

INCLUDEPATH += ../source-gen
HEADERS += ../source-gen/boss_config.h
HEADERS += ../source-gen/boss_assets.hpp
HEADERS += ../source-gen/boss_buildtag.hpp

INCLUDEPATH += ../source
SOURCES += ../source/main.cpp
SOURCES += ../source/resource.cpp
HEADERS += ../source/resource.hpp
SOURCES += ../source/zayapp.cpp
HEADERS += ../source/zayapp.hpp
SOURCES += ../source/glue/zayglue.cpp
HEADERS += ../source/glue/zayglue.hpp
SOURCES += ../source/glue/glue_app_navigation.cpp
HEADERS += ../source/glue/glue_app_navigation.hpp
SOURCES += ../source/glue/glue_depth_scene.cpp
HEADERS += ../source/glue/glue_depth_scene.hpp
SOURCES += ../source/glue/glue_device_channel.cpp
HEADERS += ../source/glue/glue_device_channel.hpp
SOURCES += ../source/glue/glue_dom.cpp
HEADERS += ../source/glue/glue_dom.hpp
SOURCES += ../source/glue/glue_file.cpp
HEADERS += ../source/glue/glue_file.hpp
HEADERS += ../source/glue/glue_json_export.hpp
SOURCES += ../source/glue/file_system_engine.cpp
SOURCES += ../source/glue/file_media_engine.cpp
SOURCES += ../source/glue/glue_file_media.cpp
HEADERS += ../source/glue/file_system_engine.hpp
HEADERS += ../source/glue/file_media_bridge.hpp
HEADERS += ../source/glue/file_media_engine.hpp
HEADERS += ../source/glue/glue_file_media.hpp
SOURCES += ../source/glue/glue_graph_and_log.cpp
HEADERS += ../source/glue/glue_graph_and_log.hpp
SOURCES += ../source/glue/glue_input.cpp
HEADERS += ../source/glue/glue_input.hpp
SOURCES += ../source/glue/glue_window_automation.cpp
HEADERS += ../source/glue/glue_window_automation.hpp
HEADERS += ../source/glue/automation_engine.hpp
HEADERS += ../source/glue/automation_json.hpp
win32|android {
    CONFIG += exceptions
    CONFIG -= precompile_header
    msvc:QMAKE_CXXFLAGS += /utf-8 /bigobj
    win32-g++:LIBS += -luser32 -lgdi32 -lpsapi
    SOURCES += ../source/glue/automation_engine.cpp
}
SOURCES += ../source/glue/glue_installation.cpp
HEADERS += ../source/glue/glue_installation.hpp
SOURCES += ../source/glue/glue_instrumentation.cpp
HEADERS += ../source/glue/glue_instrumentation.hpp
SOURCES += ../source/glue/glue_local.cpp
SOURCES += ../source/glue/glue_deploy_connection.cpp
HEADERS += ../source/glue/glue_local.hpp
HEADERS += ../source/glue/glue_files_local.hpp
HEADERS += ../source/glue/glue_appsite.hpp
HEADERS += ../source/glue/glue_deploy.hpp
HEADERS += ../source/glue/glue_deploy_local.hpp
HEADERS += ../source/glue/glue_deploy_remote.hpp
HEADERS += ../source/glue/glue_deploy_github.hpp
HEADERS += ../source/glue/glue_deploy_connection.hpp
HEADERS += ../source/glue/glue_site_picker.hpp
HEADERS += ../source/glue/glue_site_secret.hpp
HEADERS += ../source/glue/glue_site_brain.hpp
HEADERS += ../source/glue/glue_site_page.hpp
HEADERS += ../source/glue/glue_site_template.hpp
HEADERS += ../source/glue/glue_preview.hpp
HEADERS += ../source/glue/glue_text.hpp
HEADERS += ../source/glue/glue_agent.hpp
SOURCES += ../source/glue/glue_media.cpp
HEADERS += ../source/glue/glue_media.hpp
SOURCES += ../source/glue/glue_navigation_and_depth.cpp
HEADERS += ../source/glue/glue_navigation_and_depth.hpp
SOURCES += ../source/glue/glue_network.cpp
HEADERS += ../source/glue/glue_network.hpp
HEADERS += ../source/glue/glue_network_post.hpp
SOURCES += ../source/glue/glue_nodeclient.cpp
HEADERS += ../source/glue/glue_nodeclient.hpp
HEADERS += ../source/glue/glue_node_snapshot.hpp
HEADERS += ../source/glue/glue_node_refresh.hpp
SOURCES += ../source/glue/glue_payment.cpp
HEADERS += ../source/glue/glue_payment.hpp
SOURCES += ../source/glue/glue_rendering.cpp
HEADERS += ../source/glue/glue_rendering.hpp
SOURCES += ../source/glue/glue_runtime.cpp
HEADERS += ../source/glue/glue_runtime.hpp
HEADERS += ../source/glue/glue_serial_print_cp949.hpp
SOURCES += ../source/glue/glue_table.cpp
SOURCES += ../source/glue/glue_uv_apng.cpp
SOURCES += ../source/glue/uv_apng_engine.cpp
HEADERS += ../source/glue/glue_table.hpp
HEADERS += ../source/glue/glue_uv_apng.hpp
HEADERS += ../source/glue/pointer_area_state.hpp
HEADERS += ../source/glue/uv_apng_engine.hpp
SOURCES += ../source/glue/glue_vds.cpp
HEADERS += ../source/glue/glue_vds.hpp
HEADERS += ../source/glue/glue_native_state.hpp
SOURCES += ../source/dependencytable.cpp
HEADERS += ../source/dependencytable.hpp
SOURCES += ../source/vdscript/vdchannel.cpp
HEADERS += ../source/vdscript/vdchannel.hpp
SOURCES += ../source/vdscript/vds_block.cpp
HEADERS += ../source/vdscript/vds_block.hpp
SOURCES += ../source/vdscript/vds_comment.cpp
HEADERS += ../source/vdscript/vds_comment.hpp
SOURCES += ../source/vdscript/vds_loop.cpp
HEADERS += ../source/vdscript/vds_loop.hpp
SOURCES += ../source/vdscript/vds_object.cpp
HEADERS += ../source/vdscript/vds_object.hpp
SOURCES += ../source/vdscript/vdscript.cpp
HEADERS += ../source/vdscript/vdscript.hpp
SOURCES += ../source/usb/visaapi.cpp
HEADERS += ../source/usb/visaapi.hpp

ASSETS_FONT.files += ../assets/font
ASSETS_FONT.path = /assets
ASSETS_IMAGE.files += ../assets/image
ASSETS_IMAGE.path = /assets
ASSETS_SCRIPT.files += ../assets/script
ASSETS_SCRIPT.path = /assets
ASSETS_WIDGET.files += ../assets/widget
ASSETS_WIDGET.path = /assets
ASSETS_INDEX.files += ../assets/assetsindex.json
ASSETS_INDEX.path = /assets

win32{
    RC_ICONS += ../common/windows/main.ico
}

macx{
    QMAKE_BUNDLE_DATA += ASSETS_FONT
    QMAKE_BUNDLE_DATA += ASSETS_IMAGE
    QMAKE_BUNDLE_DATA += ASSETS_SCRIPT
    QMAKE_BUNDLE_DATA += ASSETS_WIDGET
    QMAKE_BUNDLE_DATA += ASSETS_INDEX
    QMAKE_INFO_PLIST = $$PWD/../common/macx/Info.plist
    QMAKE_ASSET_CATALOGS += $$PWD/../common/macx/Assets.xcassets
    QMAKE_ASSET_CATALOGS_APP_ICON = AppIcon
}

ios{
    QMAKE_BUNDLE_DATA += ASSETS_FONT
    QMAKE_BUNDLE_DATA += ASSETS_IMAGE
    QMAKE_BUNDLE_DATA += ASSETS_SCRIPT
    QMAKE_BUNDLE_DATA += ASSETS_WIDGET
    QMAKE_BUNDLE_DATA += ASSETS_INDEX
    QMAKE_INFO_PLIST = $$PWD/../common/ios/Info.plist
    QMAKE_ASSET_CATALOGS += $$PWD/../common/ios/Assets.xcassets
    QMAKE_ASSET_CATALOGS_APP_ICON = AppIcon
}

android{
    QMAKE_LFLAGS += -Wl,-z,max-page-size=16384
    QMAKE_LFLAGS += -Wl,-z,common-page-size=16384
    ASSETS_ANDROID.files = $$PWD/../assets/*
    ASSETS_ANDROID.path = /assets
    INSTALLS += ASSETS_ANDROID
    DEFINES += BOSS_ENABLE_WINDOW_AUTOMATION

    #bx261227 androiddeployqt는 출력 폴더의 res와 src를 정리한 뒤 패키지 원본을 복사한다.
    # 앱의 Manifest와 Boss2D의 공용 파일을 빌드 폴더에 함께 준비한다.
    ANDROID_PACKAGE_SOURCE_DIR = $$OUT_PWD/zayapp-android-package
    WINDOW_PLATFORM = $$clean_path($$PWD/../../Boss2D/platform/android)
    WINDOW_FILES = src/org/boss2d/platform/WindowAccess.java \
                   res/xml/window_access.xml \
                   res/values/window_access.xml

    # 이전 빌드에서만 사용하던 파일이 남지 않도록 전용 임시 폴더만 다시 만든다.
    ZAY_PACKAGE_DIR = $$shell_quote($$shell_path($$ANDROID_PACKAGE_SOURCE_DIR))
    ZAY_PACKAGE.CONFIG = no_path
    ZAY_PACKAGE.extra = $$QMAKE_DEL_TREE $$ZAY_PACKAGE_DIR
    isEmpty(QMAKE_SH): ZAY_PACKAGE.extra = if exist $$ZAY_PACKAGE_DIR $$ZAY_PACKAGE.extra
    ZAY_PACKAGE.extra += $$escape_expand(\\n\\t) $(QINSTALL) \
        $$shell_quote($$shell_path($$PWD/../common/android)) $$ZAY_PACKAGE_DIR
    for(file, WINDOW_FILES) {
        ZAY_PACKAGE.extra += $$escape_expand(\\n\\t) $(QINSTALL) \
            $$shell_quote($$shell_path($$WINDOW_PLATFORM/$$file)) \
            $$shell_quote($$shell_path($$ANDROID_PACKAGE_SOURCE_DIR/$$file))
    }
    INSTALLS += ZAY_PACKAGE
}
