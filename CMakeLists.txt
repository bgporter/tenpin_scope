# Example GUI App CMakeLists.txt

# To get started on a new GUI app, copy this entire folder (containing this file and C++ sources) to
# a convenient location, and then start making modifications. For other examples of CMakeLists for
# GUI apps, check `extras/Projucer` and `examples/DemoRunner` in the JUCE repo.

# The first line of any CMake project should be a call to `cmake_minimum_required`, which checks
# that the installed CMake will be able to understand the following CMakeLists, and ensures that
# CMake's behaviour is compatible with the named version. This is a standard CMake command, so more
# information can be found in the CMake docs.

cmake_minimum_required(VERSION 3.22)

# The oldest macOS the app runs on, and both kinds of Mac for a Release build. These have to be set before project(),
# and other systems ignore them. An empty cache entry, which CMake leaves behind when nothing was chosen, counts as not
# set. To choose your own, configure with -D.
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Oldest macOS version to support" FORCE)
endif()
if(NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Mac architectures to build for" FORCE)
endif()

# The top-level CMakeLists.txt file for a project must contain a literal, direct call to the
# `project()` command. `project()` sets up some helpful variables that describe source/binary
# directories, and the current project version. This is a standard CMake command.

project(_10PinScope VERSION 1.0.0)
set (TargetName ${PROJECT_NAME})

set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set (CMAKE_EXPORT_COMPILE_COMMANDS ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)
option(JUCE_ENABLE_MODULE_SOURCE_GROUPS "Show all module sources in IDE projects" ON)
# Debug builds always include the unit tests
option(TENPIN_ENABLE_TESTS "Include the unit tests in non-Debug builds" OFF)

# Tells apart builds of one version, such as betas. The App Store needs it to rise with every Mac build uploaded, and
# not to start again with a new version. 0 is a local build.
set(TENPIN_BUILD_NUMBER 0 CACHE STRING "Build number of a build to give out; 0 for a local build")
if(NOT TENPIN_BUILD_NUMBER MATCHES "^(0|[1-9][0-9]*)$")
    message(FATAL_ERROR "TENPIN_BUILD_NUMBER must be a whole number, not \"${TENPIN_BUILD_NUMBER}\"")
endif()

# The Mac App Store's kind of build, which runs in the App Sandbox. Every other build needs no Apple account.
option(TENPIN_APP_STORE "Make a Mac App Store build" OFF)
if(TENPIN_APP_STORE)
    if(NOT APPLE OR NOT CMAKE_GENERATOR STREQUAL "Xcode")
        message(FATAL_ERROR "TENPIN_APP_STORE needs a Mac and the Xcode generator (-G Xcode), which signs the app")
    endif()
    if(TENPIN_ENABLE_TESTS)
        message(FATAL_ERROR "TENPIN_APP_STORE and TENPIN_ENABLE_TESTS can't both be on: tests don't go to the store")
    endif()
    message(STATUS "App Store build, signed only to run on this Mac: it can't be submitted as it is")
    set(CMAKE_XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY "-")
    set(APP_STORE_ARGS
        APP_SANDBOX_ENABLED TRUE
        APP_SANDBOX_OPTIONS com.apple.security.files.user-selected.read-write
        PLIST_TO_MERGE "<plist><dict>
            <key>LSApplicationCategoryType</key><string>public.app-category.music</string>
            <key>ITSAppUsesNonExemptEncryption</key><false/>
        </dict></plist>")
endif()

if(TENPIN_BUILD_NUMBER GREATER 0)
    set(BUILD_VERSION_ARGS BUILD_VERSION ${TENPIN_BUILD_NUMBER})  # CFBundleVersion; without it, the version
endif()

# MSVC's Debug builds check every use of an STL iterator, under a global lock, and every stack frame. JUCE's text
# shaping is made of those, which left the event list unable to keep up with a device's traffic. So Debug builds here
# drop those checks, and compile JUCE optimised (below). The app's own code stays unoptimised, for the debugger, and
# the debug heap stays on. The iterator setting has to be the same in everything that is linked together.
if(MSVC)
    string(REPLACE "/RTC1" "" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")  # not allowed with /O2
    string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    add_compile_definitions($<$<CONFIG:Debug>:_ITERATOR_DEBUG_LEVEL=0>)
endif()

# If you've installed JUCE somehow (via a package manager, or directly using the CMake install
# target), you'll need to tell this project that it depends on the installed copy of JUCE. If you've
# included JUCE directly in your source tree (perhaps as a submodule), you'll need to tell CMake to
# include that subdirectory as part of the build.

add_subdirectory(modules)                    # If you've put JUCE in a subdirectory called JUCE

# If your app depends the VST2 SDK, perhaps to host VST2 plugins, CMake needs to be told where
# to find the SDK on your system. This setup should be done before calling `juce_add_gui_app`.

# juce_set_vst2_sdk_path(...)

# `juce_add_gui_app` adds an executable target with the name passed as the first argument
# (GuiAppExample here). This target is a normal CMake target, but has a lot of extra properties set
# up by default. This function accepts many optional arguments. Check the readme at
# `docs/CMake API.md` in the JUCE repo for the full list.

# JUCE makes the .icns or .ico from these. A Mac icon has a margin around its tile, and a Windows one fills its canvas.
# Windows takes its 16 and 32 px icons from the small one. The Mac gets no small one: macOS 26 draws the 32 and 64 px
# entries JUCE writes in an .icns as noise, at the large sizes too.
set(ICON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon")
if(WIN32)
    set(ICON_ARGS ICON_BIG "${ICON_DIR}/icon_big_windows.png" ICON_SMALL "${ICON_DIR}/icon_small_windows.png")
else()
    set(ICON_ARGS ICON_BIG "${ICON_DIR}/icon_big_mac.png")
endif()

# On Windows, MIDI 2.0 comes only through Windows MIDI Services. JUCE builds its backend from two NuGet packages,
# looking for each in a folder given by JUCE_<package>_PACKAGE_LOCATION. Unless those are set, fetch pinned
# copies into the build tree, checked against their SHA-256, so that a fresh clone builds without NuGet set up.
function(tenpin_fetch_nuget_package folder name version url sha256)
    set(parent "${CMAKE_BINARY_DIR}/nuget/${folder}")
    set(dir "${parent}/${name}.${version}")
    if(NOT EXISTS "${dir}/.extracted")
        # JUCE uses the first version it finds, so leave only this one
        file(GLOB old_versions "${parent}/*")
        if(old_versions)
            file(REMOVE_RECURSE ${old_versions})
        endif()
        set(archive "${parent}/${name}.${version}.nupkg")
        message(STATUS "Downloading ${name} ${version}")
        file(DOWNLOAD "${url}" "${archive}" EXPECTED_HASH SHA256=${sha256} STATUS status)
        list(GET status 0 code)
        if(code)
            list(GET status 1 reason)
            message(FATAL_ERROR "Could not download ${name} ${version} from ${url}: ${reason}")
        endif()
        file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${dir}")
        file(REMOVE "${archive}")
        file(TOUCH "${dir}/.extracted")
    endif()
endfunction()

if(WIN32)
    if(NOT JUCE_CPPWINRT_PACKAGE_LOCATION)
        tenpin_fetch_nuget_package(cppwinrt Microsoft.Windows.CppWinRT 2.0.250303.1
            https://api.nuget.org/v3-flatcontainer/microsoft.windows.cppwinrt/2.0.250303.1/microsoft.windows.cppwinrt.2.0.250303.1.nupkg
            955e3051b35db1c00177ed14ab6b7b995c3b32a53fdb6c184ea53b1dba66e439)
        set(JUCE_CPPWINRT_PACKAGE_LOCATION "${CMAKE_BINARY_DIR}/nuget/cppwinrt")
    endif()
    if(NOT JUCE_WINDOWS_MIDI_SERVICES_PACKAGE_LOCATION)
        # Not on nuget.org: Microsoft attaches it to the releases at https://github.com/microsoft/MIDI
        tenpin_fetch_nuget_package(midi2 Windows.Devices.Midi2 0.99.107-preview.15
            https://github.com/microsoft/MIDI/releases/download/inbox-preview-15/Windows.Devices.Midi2.0.99.107-preview.15.nupkg
            267a321f3d07ab4c6702684c674cf001f4198a91cc73d5d061dd03f160ff5c3f)
        set(JUCE_WINDOWS_MIDI_SERVICES_PACKAGE_LOCATION "${CMAKE_BINARY_DIR}/nuget/midi2")
    endif()
    set(PLATFORM_ARGS NEEDS_WINDOWS_MIDI_SERVICES TRUE)
endif()

juce_add_gui_app(${TargetName}
    # VERSION ...                       # Set this if the app version is different to the project version
    ${ICON_ARGS}
    ${PLATFORM_ARGS}
    ${BUILD_VERSION_ARGS}
    ${APP_STORE_ARGS}
    # DOCUMENT_EXTENSIONS ...           # Specify file extensions that should be associated with this app
    COMPANY_NAME "tetrakite LLC"
    BUNDLE_ID "com.tetrakite.10-pin-scope"  # macOS takes an app with another ID for a different app, so keep it
    COMPANY_COPYRIGHT "Copyright (c) 2025-2026 tetrakite LLC"  # also shown in the About box
    PRODUCT_NAME "10-Pin Scope")     # The name of the final executable, which can differ from the target name

# `juce_generate_juce_header` will create a JuceHeader.h for a given target, which will be generated
# into your build tree. This should be included with `#include <JuceHeader.h>`. The include path for
# this header will be automatically added to the target. The main function of the JuceHeader is to
# include all your JUCE module headers; if you're happy to include module headers directly, you
# probably don't need to call this.


# `target_sources` adds source files to a target. We pass the target that needs the sources as the
# first argument, then a visibility parameter for the sources which should normally be PRIVATE.
# Finally, we supply a list of source files that will be built into the target. This is a standard
# CMake command.

set(SOURCES_MAIN
    src/Main.cpp
    src/MainComponent.h
    src/MainComponent.cpp
    src/mainWindow.h
    src/mainWindow.cpp
)

set (SOURCES_CONTROLLER
    src/controller/settling.h
    src/controller/settling.cpp
    src/controller/appEndpointSource.h
    src/controller/appEndpointSource.cpp
    src/controller/appEndpoint.h
    src/controller/appEndpoint.cpp
    src/controller/streamResponder.h
    src/controller/streamResponder.cpp
    src/controller/endpointSolo.h
    src/controller/endpointSolo.cpp
    src/controller/endpointMutes.h
    src/controller/endpointMutes.cpp
    src/controller/captureViewer.h
    src/controller/captureViewer.cpp
    src/controller/eventFilter.h
    src/controller/eventFilter.cpp
    src/controller/pendingPackets.h
    src/controller/pendingPackets.cpp
    src/controller/profileForgetter.h
    src/controller/profileForgetter.cpp
    src/controller/sendPath.h
    src/controller/sendPath.cpp
    src/controller/midiSupport.h
    src/controller/midiSupport.cpp
    src/controller/midiController.h
    src/controller/midiController.cpp
    src/controller/deviceSource.h
    src/controller/deviceSource.cpp
    src/controller/syntheticScript.h
    src/controller/syntheticScript.cpp
    src/controller/syntheticDevice.h
    src/controller/syntheticDevice.cpp
    src/controller/syntheticDeviceSource.h
    src/controller/syntheticDeviceSource.cpp
    src/controller/trafficSource.h
    src/controller/scriptSource.h
    src/controller/scriptSource.cpp
    src/controller/endpoint.h
    src/controller/endpoint.cpp
    src/controller/ciConversation.h
    src/controller/ciConversation.cpp
    src/controller/ciConversations.h
    src/controller/ciConversations.cpp
    src/controller/ciInitiator.h
    src/controller/ciInitiator.cpp
    src/controller/ciResponder.h
    src/controller/ciResponder.cpp
    src/controller/appResponder.h
    src/controller/appResponder.cpp
    src/controller/deviceInfoUpdater.h
    src/controller/deviceInfoUpdater.cpp
    src/controller/announcer.h
    src/controller/announcer.cpp
    src/controller/ownDiscovery.h
    src/controller/ownDiscovery.cpp
    src/controller/captureGuard.h
    src/controller/captureGuard.cpp)

set (SOURCES_MODEL
    src/model/appEndpointState.h
    src/model/appEndpointState.cpp
    src/model/appEndpointSettings.h
    src/model/appEndpointSettings.cpp
    src/model/appContext.h
    src/model/appearance.h
    src/model/commands.h
    src/model/detailChoice.h
    src/model/detailChoice.cpp
    src/model/device.h
    src/model/device.cpp
    src/model/deviceInfo.h
    src/model/deviceInfo.cpp
    src/model/request.h
    src/model/request.cpp
    src/model/requestStatus.h
    src/model/requestStatus.cpp
    src/model/statusLevel.h
    src/model/savedEndpoints.h
    src/model/savedEndpoints.cpp
    src/model/endpointPairing.h
    src/model/treeChangeWatcher.h
    src/model/endpointPairing.cpp
    src/model/midiProperties.h
    src/model/midiEndpointProperties.h
    src/model/displayFormat.h
    src/model/persistentContext.h
    src/model/filterToggles.h
    src/model/filterToggles.cpp
    src/model/zoom.h
    src/model/zoom.cpp
    src/model/runtimeContext.h)


set(SOURCES_MIDI
    src/midi/umpConstants.h
    src/midi/packet.h
    src/midi/packet.cpp
    src/midi/address.h
    src/midi/address.cpp
    src/midi/ump/utility.h
    src/midi/ump/utility.cpp
    src/midi/ump/systemCommon.h
    src/midi/ump/systemCommon.cpp
    src/midi/ump/channelVoice1.h
    src/midi/ump/channelVoice1.cpp
    src/midi/ump/channelVoice2.h
    src/midi/ump/channelVoice2.cpp
    src/midi/ump/sysex7.h
    src/midi/ump/sysex7.cpp
    src/midi/ump/sysex8.h
    src/midi/ump/sysex8.cpp
    src/midi/ump/flexData.h
    src/midi/ump/flexData.cpp
    src/midi/ump/stream.h
    src/midi/ump/stream.cpp
    src/midi/ump/packetName.h
    src/midi/ump/packetName.cpp
    src/midi/check/packetCheck.h
    src/midi/check/packetCheck.cpp
    src/midi/check/specProblem.h
    src/midi/check/ciCheck.h
    src/midi/check/ciCheck.cpp
    src/midi/check/sequenceCheck.h
    src/midi/check/sequenceCheck.cpp
    src/midi/message/message.h
    src/midi/message/messageName.h
    src/midi/message/messageName.cpp
    src/midi/assembly/assembler.h
    src/midi/assembly/sysex7Assembler.h
    src/midi/assembly/sysex7Assembler.cpp
    src/midi/assembly/sysex8Assembler.h
    src/midi/assembly/sysex8Assembler.cpp
    src/midi/assembly/mixedDataSetAssembler.h
    src/midi/assembly/mixedDataSetAssembler.cpp
    src/midi/assembly/textAssembler.h
    src/midi/assembly/textAssembler.cpp
    src/midi/assembly/peAssembler.h
    src/midi/assembly/peAssembler.cpp
    src/midi/ci/ciMessage.h
    src/midi/ci/discovery.h
    src/midi/ci/discovery.cpp
    src/midi/ci/management.h
    src/midi/ci/management.cpp
    src/midi/ci/profile.h
    src/midi/ci/profile.cpp
    src/midi/ci/processInquiry.h
    src/midi/ci/processInquiry.cpp
    src/midi/ci/propertyExchange.h
    src/midi/ci/propertyExchange.cpp
    src/midi/ci/peMessage.h
    src/midi/ci/peMessage.cpp
    src/midi/ci/peDisplay.h
    src/midi/ci/peDisplay.cpp
    src/midi/ci/peHeader.h
    src/midi/ci/peHeader.cpp
    src/midi/ci/peSet.h
    src/midi/ci/peSet.cpp
    src/midi/ci/jsonPointer.h
    src/midi/ci/jsonPointer.cpp
    src/midi/ci/ciParser.h
    src/midi/ci/ciParser.cpp
    src/midi/profile/interpretation.h
    src/midi/profile/orchestralInterpreter.h
    src/midi/profile/orchestralInterpreter.cpp
    src/midi/profile/controllerInterpreter.h
    src/midi/profile/controllerInterpreter.cpp
    src/midi/profile/pianoInterpreter.h
    src/midi/profile/pianoInterpreter.cpp
    src/midi/profile/rpnState.h
    src/midi/profile/mpeInterpreter.h
    src/midi/profile/mpeInterpreter.cpp
    src/midi/profile/gm2Sounds.h
    src/midi/profile/gm2Sounds.cpp
    src/midi/profile/gm2Interpreter.h
    src/midi/profile/gm2Interpreter.cpp
    src/midi/profile/profileCoverage.h
    src/midi/profile/profileRegistry.h
    src/midi/profile/profileRegistry.cpp
    src/midi/profile/profileTracker.h
    src/midi/profile/profileTracker.cpp
    src/midi/capture/capture.h
    src/midi/capture/captureLog.h
    src/midi/capture/captureLog.cpp
    src/midi/capture/filteredView.h
    src/midi/capture/filteredView.cpp
    src/midi/capture/savedCapture.h
    src/midi/capture/savedCapture.cpp
    src/midi/capture/replay.h
    src/midi/capture/replay.cpp
    src/midi/capture/ingest.h
    src/midi/capture/ingest.cpp
    src/midi/midiTypes.h
    src/midi/midiTypes.cpp
    src/midi/handler/handlerResult.h
    src/midi/handler/packetHandler.h
    src/midi/handler/packetHandler.cpp
    src/midi/handler/messageHandler.h
    src/midi/handler/ciHandler.h
    src/midi/handler/dispatcher.h
    src/midi/handler/dispatcher.cpp
)

set(SOURCES_CI
    src/view/eventListViewCiHandler.h
    src/view/eventListViewCiHandler.cpp
)

set(SOURCES_UTILITY
    src/utility/logger.h
    src/utility/logger.cpp
    src/utility/propertyList.h
    src/utility/variantConverters.h
    src/utility/buffer.h
    src/utility/buffer.cpp
    src/utility/paletteColor.h
    src/utility/paletteColor.cpp
    src/utility/versionNumber.h
    src/utility/versionNumber.cpp
    src/utility/xmlFormat.h
    src/utility/systemContrast.h
    src/utility/systemContrast.cpp
    src/utility/stagingFolder.h
    src/utility/stagingFolder.cpp
)
if(APPLE)
    list(APPEND SOURCES_UTILITY src/utility/systemContrast_mac.mm src/utility/stagingFolder_mac.mm)
endif()

set(SOURCES_VIEW
    src/view/aboutDialog.h
    src/view/aboutDialog.cpp
    src/view/captureDialogs.h
    src/view/captureDialogs.cpp
    src/view/nativePrompt.h
    src/view/nativePrompt.cpp
    src/view/accessibleItem.h
    src/view/accessibleItem.cpp
    src/view/dataView.h
    src/view/dataView.cpp
    src/view/focusRing.h
    src/view/focusRing.cpp
    src/view/dataViewHeader.h
    src/view/dataViewHeader.cpp
    src/view/deviceInfoText.h
    src/view/deviceInfoText.cpp
    src/view/appEndpointPanel.h
    src/view/appEndpointPanel.cpp
    src/view/detailPanel.h
    src/view/detailPanel.cpp
    src/view/detailTable.h
    src/view/detailTable.cpp
    src/view/columnSet.h
    src/view/columnSet.cpp
    src/view/devicePanel.h
    src/view/devicePanel.cpp
    src/view/panelCloseButton.h
    src/view/panelIconButton.h
    src/view/segmentButton.h
    src/view/recordPanel.h
    src/view/recordPanel.cpp
    src/view/endpointInfoView.h
    src/view/endpointInfoView.cpp
    src/view/profilesView.h
    src/view/profilesView.cpp
    src/view/profilesTab.h
    src/view/profilesTab.cpp
    src/view/propertiesTab.h
    src/view/propertiesTab.cpp
    src/view/propertiesView.h
    src/view/propertiesView.cpp
    src/view/panelDivider.h
    src/view/panelDivider.cpp
    src/view/zoomHost.h
    src/view/zoomHost.cpp
    src/view/condenseAllButton.h
    src/view/condenseAllButton.cpp
    src/view/deviceView.h
    src/view/deviceView.cpp
    src/view/endpointStatus.h
    src/view/endpointStatus.cpp
    src/view/endpointButton.h
    src/view/endpointView.h
    src/view/endpointView.cpp
    src/view/valueFormat.h
    src/view/valueFormat.cpp
    src/view/eventView.h
    src/view/eventView.cpp
    src/view/eventListView.h
    src/view/eventListView.cpp
    src/view/eventListRows.h
    src/view/eventListRows.cpp
    src/view/selectedRow.h
    src/view/selectedRow.cpp
    src/view/eventListSettingsView.h
    src/view/eventListSettingsView.cpp
    src/view/recordRenderer.h
    src/view/recordRenderer.cpp
    src/view/row.h
    src/view/labeledText.h
    src/view/labeledText.cpp
    src/view/rowLayout.h
    src/view/rowLayout.cpp
    src/view/peFields.h
    src/view/peFields.cpp
    src/view/eventListViewHandler.h
    src/view/eventListViewHandler.cpp
    src/view/eventListViewMsgHandler.h
    src/view/eventListViewMsgHandler.cpp
    src/view/labeledValue.h
    src/view/labeledValue.cpp
    src/view/palette.h
    src/view/palette.cpp
    src/view/paletteSpec.h
    src/view/paletteSpec.cpp
    src/view/paletteLibrary.h
    src/view/paletteLibrary.cpp
    src/view/paletteContrast.h
    src/view/paletteContrast.cpp
    src/view/paletteChoice.h
    src/view/paletteChoice.cpp
    src/view/resizeHandle.h
    src/view/resizeHandle.cpp
    src/view/headerView.h
    src/view/headerView.cpp
    src/view/labeledComboBox.h
    src/view/labeledComboBox.cpp
    src/view/lookAndFeel.h
    src/view/lookAndFeel.cpp
)
if(APPLE)
    list(APPEND SOURCES_VIEW src/view/aboutDialog_mac.mm src/view/nativePrompt_mac.mm)
endif()

set(APP_SOURCES
    ${SOURCES_MAIN}
    ${SOURCES_CONTROLLER}
    ${SOURCES_MODEL}
    ${SOURCES_MIDI}
    ${SOURCES_CI}
    ${SOURCES_UTILITY}
    ${SOURCES_VIEW}
)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/src PREFIX "src" FILES ${APP_SOURCES})

target_sources(${TargetName}
    PRIVATE
        ${APP_SOURCES})

# `target_compile_definitions` adds some preprocessor definitions to our target. In a Projucer
# project, these might be passed in the 'Preprocessor Definitions' field. JUCE modules also make use
# of compile definitions to switch certain features on/off, so if there's a particular feature you
# need that's not on by default, check the module header for the correct flag to set here. These
# definitions will be visible both to your code, and also the JUCE module code, so for new
# definitions, pick unique names that are unlikely to collide! This is a standard CMake command.

target_compile_definitions(${TargetName}
    PRIVATE
        RUN_UNIT_TESTS=$<IF:$<OR:$<CONFIG:Debug>,$<BOOL:${TENPIN_ENABLE_TESTS}>>,1,0>
        # JUCE_WEB_BROWSER and JUCE_USE_CURL would be on by default, but you might not need them.
        JUCE_WEB_BROWSER=0  # If you remove this, add `NEEDS_WEB_BROWSER TRUE` to the `juce_add_gui_app` call
        JUCE_USE_CURL=0     # If you remove this, add `NEEDS_CURL TRUE` to the `juce_add_gui_app` call
        JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:${TargetName},JUCE_PRODUCT_NAME>"
        JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:${TargetName},JUCE_VERSION>"
        TENPIN_BUILD_NUMBER=${TENPIN_BUILD_NUMBER}
        TENPIN_APP_STORE=$<BOOL:${TENPIN_APP_STORE}>
        TENPIN_COPYRIGHT_STRING="$<TARGET_PROPERTY:${TargetName},JUCE_COMPANY_COPYRIGHT>")

# The sources are UTF-8; without this MSVC reads them in the system code page and mangles literals such as "…"
if(MSVC)
    target_compile_options(${TargetName} PRIVATE /utf-8)

    # JUCE's modules are compiled as part of the app, with its flags: optimise them in Debug builds too, see the top
    file(GLOB JUCE_MODULE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/modules/JUCE/modules/juce_*/juce_*.cpp")
    set_source_files_properties(${JUCE_MODULE_SOURCES} PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Debug>:/O2;/Ob2>")
endif()

# The notices file that ships with the app: THIRD-PARTY-NOTICES.md, then each licence text it names by path.
set(JUCE_GRAPHICS_DIR modules/JUCE/modules/juce_graphics)
set(LICENCE_FILES
    modules/cello/LICENSE
    modules/animator/LICENSE
    modules/testSuite/LICENSE
    assets/fonts/Fira_Code/OFL.txt
    assets/fonts/IBM_Plex_Sans/OFL.txt
    ${JUCE_GRAPHICS_DIR}/fonts/harfbuzz/COPYING
    ${JUCE_GRAPHICS_DIR}/image_formats/libwebp/COPYING
    ${JUCE_GRAPHICS_DIR}/drawables/lunasvg/LICENSE
    ${JUCE_GRAPHICS_DIR}/drawables/lunasvg/plutovg/LICENSE
    ${JUCE_GRAPHICS_DIR}/drawables/lunasvg/plutovg/source/FTL.TXT)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS THIRD-PARTY-NOTICES.md ${LICENCE_FILES})
file(READ THIRD-PARTY-NOTICES.md NOTICES)
string(ASCII 169 LATIN1_COPYRIGHT)
foreach(LICENCE_FILE IN LISTS LICENCE_FILES)
    file(READ "${LICENCE_FILE}" LICENCE_TEXT)
    if(LICENCE_FILE MATCHES "FTL.TXT$")  # the one that isn't UTF-8
        string(REPLACE "${LATIN1_COPYRIGHT}" "(c)" LICENCE_TEXT "${LICENCE_TEXT}")
    endif()
    string(APPEND NOTICES "\n\n==== ${LICENCE_FILE} ====\n\n${LICENCE_TEXT}")
endforeach()
string(ASCII 239 187 191 UTF8_BOM)  # so that text editors don't guess another encoding
set(NOTICES_FILE "${CMAKE_CURRENT_BINARY_DIR}/Third-Party Notices.txt")
file(WRITE "${NOTICES_FILE}" "${UTF8_BOM}${NOTICES}")

if(APPLE)
    target_sources(${TargetName} PRIVATE "${NOTICES_FILE}")
    set_source_files_properties("${NOTICES_FILE}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
else()
    add_custom_command(TARGET ${TargetName} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${NOTICES_FILE}" "$<TARGET_FILE_DIR:${TargetName}>"
        VERBATIM)
endif()

# Until Windows has Windows.Devices.Midi2 in the box (from 2027), the app carries its own copy of the API beside the
# exe; once Windows has one, Windows' copy is used instead. The package's MSBuild targets do this copy only for
# MSBuild projects, so do it here. See docs/research/windows-midi2.md.
if(WIN32)
    string(TOLOWER "${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}" MIDI2_ARCH)
    set(MIDI2_RUNTIME_DIR "${WindowsMIDIServices_root_dir}/runtimes/win-${MIDI2_ARCH}/native")
    if(NOT EXISTS "${MIDI2_RUNTIME_DIR}/Windows.Devices.Midi2.dll")
        message(FATAL_ERROR "No Windows.Devices.Midi2.dll for ${MIDI2_ARCH} in ${MIDI2_RUNTIME_DIR}")
    endif()
    add_custom_command(TARGET ${TargetName} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${MIDI2_RUNTIME_DIR}/Windows.Devices.Midi2.dll"
                "${MIDI2_RUNTIME_DIR}/Windows.Devices.Midi2.pri" "$<TARGET_FILE_DIR:${TargetName}>"
        VERBATIM)
endif()

# If your target needs extra binary assets, you can add them here. The first argument is the name of
# a new static library target that will include all the binary resources. There is an optional
# `NAMESPACE` argument that can specify the namespace of the generated binary data class. Finally,
# the SOURCES argument should be followed by a list of source files that should be built into the
# static library. These source files can be of any kind (wav data, images, fonts, icons etc.).
# Conversion to binary-data will happen when your target is built.

juce_add_binary_data(FontData NAMESPACE FontData
    SOURCES
        assets/fonts/Fira_Code/FiraCode-VariableFont_wght.ttf
        "assets/fonts/IBM_Plex_Sans/IBMPlexSans-VariableFont_wdth,wght.ttf"
    )

file(GLOB IMAGE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/images/*.svg")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/images")

juce_add_binary_data(ImageData NAMESPACE ImageData HEADER_NAME ImageData.h
    SOURCES
        ${IMAGE_FILES}
    )

juce_add_binary_data(PaletteData NAMESPACE PaletteData HEADER_NAME PaletteData.h
    SOURCES
        assets/palettes/Default.palette
        assets/palettes/HighContrast.palette
    )

target_include_directories(${TargetName} PUBLIC 
    ${CMAKE_CURRENT_SOURCE_DIR}/modules/
    ${CMAKE_CURRENT_SOURCE_DIR}/src/
    )
# `target_link_libraries` links libraries and JUCE modules to other libraries or executables. Here,
# we're linking our executable target to the `juce::juce_gui_extra` module. Inter-module
# dependencies are resolved automatically, so `juce_core`, `juce_events` and so on will also be
# linked automatically. If we'd generated a binary data target above, we would need to link to it
# here too. This is a standard CMake command.

target_link_libraries(${TargetName}  
    PRIVATE
        FontData
        ImageData
        PaletteData
        juce::juce_gui_extra
        juce::juce_audio_basics
        juce::juce_audio_devices
        cello::cello
        friz::friz
        testSuite::testSuite 
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

juce_generate_juce_header(${TargetName})

# A Debug build is only for the Mac that makes it, which halves the compiling. CMake has no variable that sets this for
# every target, so a new target has to be added here.
if(APPLE AND CMAKE_HOST_SYSTEM_PROCESSOR IN_LIST CMAKE_OSX_ARCHITECTURES)
    set_target_properties(${TargetName} FontData ImageData PaletteData
        PROPERTIES OSX_ARCHITECTURES_DEBUG "${CMAKE_HOST_SYSTEM_PROCESSOR}")
endif()
