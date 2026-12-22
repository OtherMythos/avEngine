cmake_minimum_required(VERSION 3.5)
project(av)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_SYSTEM_VERSION 24)

if("${PLATFORM}" STREQUAL "android")
    #TODOANDROID Remove the specific names
    set(NDK_LOCATION "" CACHE FILEPATH "")
    set(CMAKE_TOOLCHAIN_FILE "${NDK_LOCATION}/build/cmake/android.toolchain.cmake")

    set( APP_GLUE_DIR ${NDK_LOCATION}/sources/android/native_app_glue )
    include_directories( ${APP_GLUE_DIR} )
    add_library( app-glue STATIC ${APP_GLUE_DIR}/android_native_app_glue.c )

    set( ANDROID_CPU_FEATURES_DIR ${ANDROID_NDK}/sources/android/cpufeatures )
    include_directories( ${ANDROID_CPU_FEATURES_DIR} )
    add_library( cpufeatures STATIC ${ANDROID_CPU_FEATURES_DIR}/cpu-features.c )
endif()

include(CMake/CheckGit.cmake)
CheckGitSetup()

#Default to debug
set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "")
if(NOT DEFINED CMAKE_BUILD_TYPE OR CMAKE_BUILD_TYPE STREQUAL "")
    set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "" FORCE)
endif()

set( CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -DDEBUG=1 -D_DEBUG=1" )

set(AV_LIBS_DIR "${CMAKE_SOURCE_DIR}/Dependencies/avBuilt/${CMAKE_BUILD_TYPE}" CACHE FILEPATH "")
#TODO this should be more descriptive, i.e ios, android, etc . Not OS64.
set(PLATFORM "Desktop" CACHE STRING "")
set(AV_PROJECT_DIR "" CACHE FILEPATH "")

set(TEST_MODE TRUE CACHE BOOL "Enable or disable the engine testing capabilities.")
set(DEBUGGING_TOOLS TRUE CACHE BOOL "Enable or disable the engine developer tools.")
set(DEBUG_SERVER TRUE CACHE BOOL "Enable the agent debug HTTP server (desktop only). A localhost REST API for inspecting and driving the engine.")
set(SCRIPT_PROFILER TRUE CACHE BOOL "Compile in the Squirrel script profiler, enabled at runtime with --profileScripts.")
set(USE_STATIC_PLUGINS FALSE CACHE BOOL "Attempt to compile a 'StaticPlugins.h' file from the AV_PROJECT_DIR variable")
set(AV_PLAYER FALSE CACHE BOOL "Build the iOS project player")
set(AV_PLAYER_BUNDLE_ID "com.othermythos.av" CACHE STRING "iOS bundle identifier")
set(AV_PLAYER_DISPLAY_NAME "av")
set(BUILD_UNIT_TESTS TRUE CACHE BOOL "Build the unit tests.")
set(ENABLE_ADMOB FALSE CACHE BOOL "Enable Google AdMob monetisation support. Only implemented on iOS.")
set(ADMOB_IOS_APP_ID "" CACHE STRING "AdMob iOS App ID (ca-app-pub-xxxxx~yyyyy). Required when ENABLE_ADMOB is ON for iOS builds.")
set(ENABLE_MICROTRANSACTIONS FALSE CACHE BOOL "Enable in-app purchase support through StoreKit. Only implemented on iOS.")

if(${USE_STATIC_PLUGINS})
    if("${AV_PROJECT_DIR}" STREQUAL "")
        message( FATAL_ERROR "Requested USE_STATIC_PLUGINS without providing a AV_PROJECT_DIR value.")
    endif()
endif()

#The agent debug server is a desktop-only tool. Exclude it from mobile builds.
if("${PLATFORM}" STREQUAL "OS64" OR "${PLATFORM}" STREQUAL "android")
    set(DEBUG_SERVER FALSE)
endif()

message(STATUS "")
message(STATUS "==================== avEngine Build Configuration ====================")
message(STATUS "Platform:               ${PLATFORM}")
message(STATUS "Build type:             ${CMAKE_BUILD_TYPE}")
message(STATUS "Test mode:              ${TEST_MODE}")
message(STATUS "Debugging tools:        ${DEBUGGING_TOOLS}")
message(STATUS "Debug server:           ${DEBUG_SERVER}")
message(STATUS "Script profiler:        ${SCRIPT_PROFILER}")
message(STATUS "Unit tests:             ${BUILD_UNIT_TESTS}")
message(STATUS "Static plugins:         ${USE_STATIC_PLUGINS}")
message(STATUS "AdMob:                  ${ENABLE_ADMOB}")
message(STATUS "Microtransactions:      ${ENABLE_MICROTRANSACTIONS}")
message(STATUS "========================================================================")
message(STATUS "")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/CMake")
add_subdirectory(CMake)

include_directories(src)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++11 -pthread")

file(GLOB_RECURSE srcs "src/*.cpp")
file(GLOB_RECURSE hdrs "src/*.h")

list(REMOVE_ITEM srcs "${PROJECT_SOURCE_DIR}/src/Platforms/Main.cpp")

set(ENTRY_FILE "src/Platforms/Main.cpp")

set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS 1)

if(TEST_MODE)
    add_definitions(-DTEST_MODE)
endif()

if(DEBUGGING_TOOLS)
    add_definitions(-DDEBUGGING_TOOLS)
endif()

if(ENABLE_ADMOB)
    add_definitions(-DENABLE_ADMOB)
endif()

if(ENABLE_MICROTRANSACTIONS)
    add_definitions(-DENABLE_MICROTRANSACTIONS)
endif()

if(ENABLE_ADMOB OR ENABLE_MICROTRANSACTIONS)
    add_definitions(-DENABLE_MONETISATION)
endif()

#Parse the project directory whenever one is provided. This populates
#PROJ_TO_BUNDLE so the project's data is copied into the app bundle, independent
#of whether the project registers any native plugins.
if(NOT "${AV_PROJECT_DIR}" STREQUAL "")
    add_subdirectory(${AV_PROJECT_DIR} projectStaticPlugins)
endif()

if(AV_PLAYER)
    if(NOT APPLE OR NOT "${PLATFORM}" STREQUAL "OS64")
        message(FATAL_ERROR "AV_PLAYER requires an iOS OS64 build")
    endif()
    if("${AV_PROJECT_DIR}" STREQUAL "")
        message(FATAL_ERROR "AV_PLAYER requires AV_PROJECT_DIR")
    endif()
    add_definitions(-DAV_PLAYER)
    set_source_files_properties(${AV_PLAYER_SOURCES} PROPERTIES COMPILE_FLAGS "-fobjc-arc")
endif()

if(USE_STATIC_PLUGINS)
    add_definitions(-DUSE_STATIC_PLUGINS)
endif()

if("${PLATFORM}" STREQUAL "OS64")
    add_definitions(-DTARGET_APPLE_IPHONE)
endif()
if("${PLATFORM}" STREQUAL "android")
    add_definitions(-DTARGET_ANDROID)
endif()

if(DEBUG_SERVER)
    add_definitions(-DDEBUG_SERVER)
    include_directories(${AV_LIBS_DIR}/cpp-httplib)
    include_directories(${AV_LIBS_DIR}/stb)
    find_package(AVFFmpeg CONFIG REQUIRED
        PATHS "${AV_LIBS_DIR}/ffmpeg/lib/cmake/AVFFmpeg" NO_DEFAULT_PATH)
endif()

#The script profiler pulls in no extra dependencies, so unlike the debug server it is
#available on every platform. It costs nothing until --profileScripts is passed.
if(SCRIPT_PROFILER)
    add_definitions(-DSCRIPT_PROFILER)
endif()

include_directories(${AV_LIBS_DIR}/sds_library/include/sds)
include_directories(${AV_LIBS_DIR}/spdlog/include)
include_directories(${AV_LIBS_DIR}/filesystem/)
include_directories(${AV_LIBS_DIR}/tinyxml2/)

list(APPEND srcs
    "${AV_LIBS_DIR}/tinyxml2/tinyxml2.cpp"
)

add_compile_definitions(AL_LIBTYPE_STATIC)

include_directories(
    ${Colibri_INCLUDE_DIR}
    ${Squirrel_INCLUDE_DIR}
    ${Ogre_INCLUDE_DIR}
    ${EntityX_INCLUDE_DIR}
    ${Bullet_INCLUDE_DIR}
    ${OpenALSoft_INCLUDE_DIR}
    ${LibSndFile_INCLUDE_DIR}
    ${RLottie_INCLUDE_DIR}

    ${RAPIDJSON_INCLUDE}

    ${SDL3_INCLUDE_DIRS}

    ${StaticPluginIncludes}
)

if(NOT APPLE AND NOT "${PLATFORM}" STREQUAL "android")
    add_library(avCore SHARED
        ${srcs}
        ${hdrs}
    )
endif()

if(APPLE)
    set(CMAKE_CXX_FLAGS "-x objective-c++")
    set(CMAKE_SIZEOF_VOID_P 4)
    set(CMAKE_XCODE_ATTRIBUTE_GCC_VERSION "com.apple.compilers.llvm.clang.1_0")
    set(CMAKE_XCODE_ATTRIBUTE_CLANG_CXX_LANGUAGE_STANDARD "c++11")
    set(CMAKE_XCODE_ATTRIBUTE_CLANG_CXX_LIBRARY "libc++")

    set(APP_BUNDLE_IDENTIFIER "com.othermythos.av")
    set(PRODUCT_NAME "av")

    set(MACOSX_BUNDLE_INFO_STRING ${APP_BUNDLE_IDENTIFIER})
    set(MACOSX_BUNDLE_GUI_IDENTIFIER ${APP_BUNDLE_IDENTIFIER})
    set(MACOSX_BUNDLE_BUNDLE_NAME "av")

    #TODO these are used by SDL3, but some of them seem unecessary i.e carbon.
    #Is there a way to get rid of them?
    set(Frameworks
        "-framework AudioToolbox"
        "-framework CoreAudio"
        "-framework CoreVideo"
        "-framework CoreMedia"
        "-framework AVFoundation"
        "-framework CoreFoundation"
        "-framework QuartzCore"
        "-framework IOKit"
        "-framework Metal"
        "-framework CoreHaptics"
        "-framework GameController"
    )
    if("${PLATFORM}" STREQUAL "OS64")
        set(Frameworks
            ${Frameworks}
            "-framework CoreText"
            "-framework CoreGraphics"
            "-framework CoreHaptics"
            "-framework CoreMotion"
            "-framework GameController"
            "-framework AVFAudio"
            "-framework UIKit"
            "-framework OpenGLES"
        )
    else()
        set(Frameworks
            ${Frameworks}
            "-framework Carbon"
            "-framework Cocoa"
            "-framework ForceFeedback"
            "-weak_framework UniformTypeIdentifiers"
        )
    endif()

    find_library(iconv libiconv.tbd)

    #Collect the files together in one place in the binary dir.
    #I have to do it like this here because CMake's facilities to copy to the macos bundle are pretty limited.
    #This makes it difficult to pull the Colibri Hlms files from a different location.
    execute_process (
        COMMAND bash -c "rm -rf ${CMAKE_BINARY_DIR}/Hlms;cp -r ${AV_LIBS_DIR}/ogre2/Media/Hlms ${CMAKE_BINARY_DIR}/Hlms;cp -r ${AV_LIBS_DIR}/colibri/data/Hlms/Colibri ${CMAKE_BINARY_DIR}/Hlms"
        OUTPUT_VARIABLE outVar
    )

    file(GLOB OGRE_HLMS_SHADERS
        ${CMAKE_CURRENT_LIST_DIR}/setup/essential
        ${CMAKE_BINARY_DIR}/Hlms
    )
    set_source_files_properties(${OGRE_HLMS_SHADERS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)

    set(executable_extras
        "src/Window/SDL3Window/MacOS/MacOSUtils.mm"

        ${OGRE_HLMS_SHADERS}
    )

    if("${PLATFORM}" STREQUAL "OS64")
        set(executable_extras
            ${executable_extras}
            ${CMAKE_CURRENT_LIST_DIR}/setup/ios/launchScreen.storyboard
        )
    else()
        #macos needs the libraries to include them as frameworks.
        set(executable_extras
            ${executable_extras}
            ${Ogre_LIBRARY}
        )
    endif()

    if(NOT "${AV_PROJECT_DIR}" STREQUAL "" AND NOT AV_PLAYER)
        #Remove any hidden files from the glob.
        if(NOT "${PROJ_TO_BUNDLE}" STREQUAL "")

            message("Copying to bundle: ${PROJ_TO_BUNDLE}")
            set_source_files_properties(${PROJ_TO_BUNDLE} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)

            set(executable_extras
                ${executable_extras}

                ${PROJ_TO_BUNDLE}
            )
        endif()
    endif()

endif()

if(APPLE)
    add_executable(${CMAKE_PROJECT_NAME}
        MACOSX_BUNDLE

        ${srcs}
        ${hdrs}
        ${ENTRY_FILE}

        ${AV_PLAYER_SOURCES}

        ${executable_extras}
    )
    add_dependencies(git_version AlwaysCheckGit)
    add_dependencies(${PROJECT_NAME} git_version)
elseif("${PLATFORM}" STREQUAL "android")
    add_library(${CMAKE_PROJECT_NAME} SHARED
        ${srcs}
        ${hdrs}

        ${ENTRY_FILE}

        ${executable_extras}
    )
    add_dependencies(git_version AlwaysCheckGit)
else()
    add_executable(${CMAKE_PROJECT_NAME}
        ${ENTRY_FILE}
    )
endif()

if(APPLE)
    set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES XCODE_ATTRIBUTE_LD_RUNPATH_SEARCH_PATHS "@executable_path/Frameworks")
    if(AV_PLAYER)
        target_link_libraries(${CMAKE_PROJECT_NAME} ${AV_PLAYER_LIBRARIES})
        set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES
            XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "com.othermythos.avplayer"
            XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "18.0")
    endif()

    if("${PLATFORM}" STREQUAL "OS64")
        if(AV_PLAYER)
            set(AV_PLAYER_BUNDLE_ID "com.othermythos.avplayer")
            set(AV_PLAYER_DISPLAY_NAME "avPlayer")
            set(AV_PLAYER_PLIST_ENTRIES "<key>CFBundleURLTypes</key><array><dict><key>CFBundleURLName</key><string>com.othermythos.avplayer</string><key>CFBundleURLSchemes</key><array><string>avplayer</string></array></dict></array><key>CFBundleDocumentTypes</key><array><dict><key>CFBundleTypeName</key><string>ZIP Archive</string><key>LSItemContentTypes</key><array><string>public.zip-archive</string></array><key>LSHandlerRank</key><string>Alternate</string></dict></array><key>LSSupportsOpeningDocumentsInPlace</key><false/><key>NSAppTransportSecurity</key><dict><key>NSAllowsArbitraryLoads</key><true/></dict><key>NSLocalNetworkUsageDescription</key><string>avPlayer downloads projects from the build indexes you add.</string>")
        endif()
        #Generate Info.plist from template, injecting ADMOB_IOS_APP_ID
        configure_file(
            ${CMAKE_CURRENT_LIST_DIR}/setup/ios/Info.plist.in
            ${CMAKE_BINARY_DIR}/Info.plist
            @ONLY
        )
        set_target_properties(
            ${CMAKE_PROJECT_NAME}
            PROPERTIES
            MACOSX_BUNDLE_INFO_PLIST
            ${CMAKE_BINARY_DIR}/Info.plist
        )
    else()
        set_target_properties(
            ${CMAKE_PROJECT_NAME}
            PROPERTIES
            MACOSX_BUNDLE_INFO_PLIST
            ${CMAKE_CURRENT_LIST_DIR}/setup/plist.in
        )
    endif()

    set_source_files_properties(
        ${Ogre_LIBRARY}
    PROPERTIES MACOSX_PACKAGE_LOCATION Frameworks)
endif()

if(MSVC)
    if(${MSVC_VERSION} GREATER_EQUAL 1915)
        # You must acknowledge that you understand MSVC resolved a byte alignment issue in this compiler
        # We get this due to using Eigen objects and allocating those objects with make_shared
        target_compile_definitions( avCore PRIVATE _DISABLE_EXTENDED_ALIGNED_STORAGE )
    endif()
endif()

#TODO find a cleaner way than this to link for the two different platforms.
if("${PLATFORM}" STREQUAL "android")
    message("Building for Android")

    include_directories(/tmp/generated)

    target_link_libraries(${CMAKE_PROJECT_NAME}
        dl

        #TODO figure this out
        log
        vulkan
        android
        app-glue
        cpufeatures
        OpenSLES
        atomic
        ${iconv_lib}

        #${wayland_lib}

        ${Ogre_LIBRARY}
        ${EntityX_LIBRARY}

        ${Ogre_LIBRARY}
        ${EntityX_LIBRARY}
        ${RLottie_LIBRARY}
        ${Squirrel_STD_LIBRARY}
        ${Squirrel_LIBRARY}
        ${SDL3_LIBRARIES}
        ${Bullet_LIBRARY}
        ${Colibri_LIBRARY}
        ${OpenALSoft_LIBRARY}
        ${LibSndFile_LIBRARY}

        ${StaticPluginLibraries}

        git_version

    )
elseif( UNIX AND NOT APPLE)
    find_library(wayland_lib
        NAMES wayland-client libwayland-client
    )

    include_directories(/tmp/generated)

    target_link_libraries(avCore
        dl

        ${wayland_lib}

        ${Ogre_LIBRARY}
        ${EntityX_LIBRARY}
        ${RLottie_LIBRARY}

        git_version
    )
    if(CMAKE_SYSTEM_NAME MATCHES "Linux")
        message("Building for Linux")
    else()
        message("Building for BSD")
        include_directories(/usr/local/include/)
        find_library(iconv_lib
            NAMES iconv
            PATHS /usr/local/lib/
        )
        target_link_libraries(avCore
            ${iconv_lib}
            usbhid
        )
    endif()

    #Native plugins resolve Squirrel and SDL against this executable. Squirrel is linked whole so every
    #function exists, not just the ones the engine calls, and pluginExports.list exports the lot.
    set(AV_PLUGIN_EXPORTS_LIST "${CMAKE_CURRENT_LIST_DIR}/CMake/pluginExports.list")
    target_link_libraries(${CMAKE_PROJECT_NAME}
        avCore

        -Wl,--whole-archive
        ${Squirrel_STD_LIBRARY}
        ${Squirrel_LIBRARY}
        -Wl,--no-whole-archive
        ${SDL3_LIBRARIES}
        ${Bullet_LIBRARY}
        ${Colibri_LIBRARY}
        ${OpenALSoft_LIBRARY}
        ${LibSndFile_LIBRARY}

        ${StaticPluginLibraries}

        "-Wl,--dynamic-list=${AV_PLUGIN_EXPORTS_LIST}"
    )
    set_property(TARGET ${CMAKE_PROJECT_NAME} APPEND PROPERTY LINK_DEPENDS "${AV_PLUGIN_EXPORTS_LIST}")
elseif(APPLE)
    if("${PLATFORM}" STREQUAL "OS64")
        message("Building for iOS")

        set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES
            MACOSX_BUNDLE TRUE
            XCODE_ATTRIBUTE_INSTALL_PATH "$(LOCAL_APPS_DIR)"
            XCODE_ATTRIBUTE_GCC_GENERATE_DEBUGGING_SYMBOLS "YES"
            XCODE_ATTRIBUTE_CONFIGURATION_BUILD_DIR "$(inherited)"
        )

        set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/setup/Assets.xcassets PROPERTIES
            MACOSX_PACKAGE_LOCATION Resources
        )
        target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/setup/Assets.xcassets)

        set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES
            XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME  "AppIcon"
        )

        target_sources(${CMAKE_PROJECT_NAME} PRIVATE
            ${CMAKE_CURRENT_LIST_DIR}/src/System/DataStore/iOS/iosDataStore.mm
        )

        if(ENABLE_ADMOB)
            if("${ADMOB_IOS_APP_ID}" STREQUAL "")
                message(WARNING "ENABLE_ADMOB is ON but ADMOB_IOS_APP_ID is empty. The app will crash at launch without a valid AdMob App ID in Info.plist.")
            endif()
            find_package(GoogleMobileAds REQUIRED)
            target_sources(${CMAKE_PROJECT_NAME} PRIVATE
                ${CMAKE_CURRENT_LIST_DIR}/src/System/Advertising/iOS/iosAdManager.mm
                ${GOOGLE_MOBILE_ADS_SDK_ROOT}/GoogleMobileAdsPlaceholder.swift
            )
            set_source_files_properties(
                ${GOOGLE_MOBILE_ADS_SDK_ROOT}/GoogleMobileAdsPlaceholder.swift
                PROPERTIES
                LANGUAGE Swift
            )
            set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES
                XCODE_ATTRIBUTE_SWIFT_VERSION "5.0"
            )
            target_link_libraries(${CMAKE_PROJECT_NAME}
                ${GOOGLE_MOBILE_ADS_FRAMEWORKS}
            )
            #Weak link JavaScriptCore for GoogleMobileAds OMID support
            target_link_options(${CMAKE_PROJECT_NAME} PRIVATE
                "LINKER:-weak_framework,JavaScriptCore"
            )
        endif()

        if(ENABLE_MICROTRANSACTIONS)
            target_sources(${CMAKE_PROJECT_NAME} PRIVATE
                ${CMAKE_CURRENT_LIST_DIR}/src/System/Microtransaction/iOS/iosPurchaseManager.mm
            )
            target_link_libraries(${CMAKE_PROJECT_NAME}
                "-framework StoreKit"
            )
        endif()

    else()
        message("Building for MacOS")

        #The executable already exports every global for plugins, but a few sqstd helpers are only
        #linked if the engine calls them. Load the whole library so plugins get the complete API.
        target_link_libraries(${CMAKE_PROJECT_NAME} "-Wl,-force_load,${Squirrel_STD_LIBRARY}")
    endif()

    target_link_libraries(${CMAKE_PROJECT_NAME}
        ${Squirrel_STD_LIBRARY}
        ${Squirrel_LIBRARY}
        ${Ogre_LIBRARY}
        ${EntityX_LIBRARY}
        ${SDL3_LIBRARIES}
        ${Colibri_LIBRARY}
        ${Bullet_LIBRARY}
        ${OpenALSoft_LIBRARY}
        ${LibSndFile_LIBRARY}

        ${StaticPluginLibraries}

        ${Frameworks}
        ${iconv}

        ${Colibri_LIBRARY}
        ${SDL3_LIBRARIES}

        ${RLottie_LIBRARY}

        git_version
    )
else()
    message("Building for Windows")

    target_link_libraries(avCore
        winmm.lib
        ${Squirrel_STD_LIBRARY}
        ${Squirrel_LIBRARY}
        ${Ogre_LIBRARY}
        ${EntityX_LIBRARY}
        ${SDL3_LIBRARIES}
        ${Colibri_LIBRARY}
        ${Bullet_LIBRARY}
        ${OpenALSoft_LIBRARY}
        ${LibSndFile_LIBRARY}
        ${RLottie_LIBRARY}

        ${StaticPluginLibraries}

        git_version
    )

    target_link_libraries(${CMAKE_PROJECT_NAME}
        avCore

        ${Colibri_LIBRARY}
        ${SDL3_LIBRARIES}
    )

    #Export the Squirrel API from avCore.dll so plugins can link avCore.lib for it. SDL needs nothing
    #here, as on Windows it is already a DLL plugins can link to themselves.
    get_filename_component(AV_LINKER_DIR "${CMAKE_LINKER}" DIRECTORY)
    find_program(AV_DUMPBIN dumpbin HINTS "${AV_LINKER_DIR}")
    if(NOT AV_DUMPBIN)
        message(FATAL_ERROR "dumpbin was not found next to the linker, so the Squirrel API can't be exported for plugins.")
    endif()
    set(AV_PLUGIN_EXPORTS_CPP "${CMAKE_CURRENT_BINARY_DIR}/pluginExports/PluginExports.cpp")
    add_custom_command(
        OUTPUT "${AV_PLUGIN_EXPORTS_CPP}"
        COMMAND ${CMAKE_COMMAND}
            "-DDUMPBIN=${AV_DUMPBIN}"
            "-DLIBS=${Squirrel_LIBRARY}|${Squirrel_STD_LIBRARY}"
            "-DOUTPUT=${AV_PLUGIN_EXPORTS_CPP}"
            -P "${CMAKE_CURRENT_LIST_DIR}/CMake/GeneratePluginExports.cmake"
        DEPENDS "${Squirrel_LIBRARY}" "${Squirrel_STD_LIBRARY}" "${CMAKE_CURRENT_LIST_DIR}/CMake/GeneratePluginExports.cmake"
        COMMENT "Generating the Squirrel exports for plugins"
        VERBATIM
    )
    target_sources(avCore PRIVATE "${AV_PLUGIN_EXPORTS_CPP}")

    if(DEBUG_SERVER)
        #cpp-httplib requires the Windows sockets library.
        target_link_libraries(avCore ws2_32.lib)
    endif()
endif()

if(${BUILD_UNIT_TESTS})
    message("Building unit tests")
    add_subdirectory(test/unit)
else()
    message("Not building unit tests")
endif()

if(DEBUG_SERVER)
    if(APPLE)
        target_link_libraries(av AVFFmpeg::FFmpeg)
    else()
        target_link_libraries(avCore AVFFmpeg::FFmpeg)
    endif()
endif()

if(UNIX AND NOT APPLE AND NOT "${PLATFORM}" STREQUAL "android")
    message("Symlink to be ${LIB_RENDERSYSTEM_OPENGL} -> ${CMAKE_BINARY_DIR}/RenderSystem_GL3Plus.so")
    ADD_CUSTOM_TARGET(link_opengl ALL
        COMMAND ${CMAKE_COMMAND} -E create_symlink ${LIB_RENDERSYSTEM_OPENGL} ${CMAKE_BINARY_DIR}/RenderSystem_GL3Plus.so)

    message("Symlink to be ${LIB_RENDERSYSTEM_VULKAN} -> ${CMAKE_BINARY_DIR}/RenderSystem_Vulkan.so")
    ADD_CUSTOM_TARGET(link_vulkan ALL
        COMMAND ${CMAKE_COMMAND} -E create_symlink ${LIB_RENDERSYSTEM_VULKAN} ${CMAKE_BINARY_DIR}/RenderSystem_Vulkan.so)

    message("Symlink to be ${LIB_PARTICLE_FX} -> ${CMAKE_BINARY_DIR}/Plugin_ParticleFX.so")
    ADD_CUSTOM_TARGET(link_particlefx ALL
        COMMAND ${CMAKE_COMMAND} -E create_symlink ${LIB_PARTICLE_FX} ${CMAKE_BINARY_DIR}/Plugin_ParticleFX.so)
endif()

if(WIN32)
    #file(COPY ${Ogre_ROOT}/Media/Hlms DESTINATION ${CMAKE_BINARY_DIR})
    add_custom_command(TARGET av POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${AV_LIBS_DIR}/ogre2/Media/Hlms
        $<TARGET_FILE_DIR:av>/Hlms)
elseif(UNIX AND NOT APPLE)
    file(COPY ${Ogre_ROOT}/share/OGRE/Media/Hlms DESTINATION ${CMAKE_BINARY_DIR})
endif()

# add_custom_command(TARGET av PRE_BUILD
#         COMMAND ${CMAKE_COMMAND} -E copy_directory
#         ${Ogre_ROOT}/Media/Hlms DESTINATION
#         $<TARGET_FILE_DIR:av>/Hlms)

#file(COPY ${AV_LIBS_DIR}/colibri/data/Hlms/Colibri DESTINATION ${CMAKE_BINARY_DIR}/Hlms/)
#file(COPY ${CMAKE_CURRENT_LIST_DIR}/setup/essential DESTINATION ${CMAKE_BINARY_DIR})

#Copy android resources to assets
if("${PLATFORM}" STREQUAL "android")
    set(COPY_COMMANDS "")
    foreach(item IN LISTS PROJ_TO_BUNDLE)
        get_filename_component(name "${item}" NAME)
        if(IS_DIRECTORY "${item}")
            list(APPEND COPY_COMMANDS
                COMMAND ${CMAKE_COMMAND} -E copy_directory "${item}" "${CMAKE_CURRENT_LIST_DIR}/../assets/${name}")
        else()
            list(APPEND COPY_COMMANDS
                COMMAND ${CMAKE_COMMAND} -E copy "${item}" "${CMAKE_CURRENT_LIST_DIR}/../assets")
        endif()
    endforeach()

    if(NOT COPY_COMMANDS STREQUAL "")
        message("Copying resources: ${COPY_COMMANDS}")
	execute_process(
            ${COPY_COMMANDS}
        )
    else()
        message("No resources to copy into the asset bundle.")
    endif()
endif()

if(NOT APPLE)
    add_custom_command(TARGET av POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${PROJECT_SOURCE_DIR}/setup/essential"
            $<TARGET_FILE_DIR:av>/essential)

    add_custom_command(TARGET av POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${AV_LIBS_DIR}/colibri/data/Hlms/Colibri
            $<TARGET_FILE_DIR:av>/Hlms/Colibri)

    if(WIN32)
        add_custom_command(TARGET av POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy
                ${OGRE_HLMS_PBS_DLL} ${OGRE_HLMS_UNLIT_DLL} ${OGRE_MAIN_DLL} ${OGRE_RENDER_GL_DLL} ${OGRE_RENDER_D3D11_DLL} ${OGRE_RENDER_VULKAN_DLL} ${OGRE_PLUGIN_PARTICLE_DLL} ${LIB_Z_DLL} ${SDL3_DLL} ${RLOTTIE_DLL} ${OGRE_AMD_ARGS}
                $<TARGET_FILE_DIR:av>)
    endif()
endif()
