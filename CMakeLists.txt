cmake_minimum_required(VERSION 3.22)
project(WapMap C CXX)

##----------------------------------------
## The editor builds on Windows and Linux. The code that reads and writes the game's files (shared/) builds
## on any system, on its own: cmake -S . -B build -DWAPMAP_BUILD_APP=OFF
##
## On Linux the editor needs the development packages of Lua 5.4, curl, OpenGL and X11, for example on Ubuntu:
## liblua5.4-dev libcurl4-openssl-dev libgl-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev
## libxi-dev libxss-dev libxtst-dev, and libasound2-dev or libpulse-dev for the sound.
##----------------------------------------

if (WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(WAPMAP_BUILD_APP_DEFAULT ON)
else ()
    set(WAPMAP_BUILD_APP_DEFAULT OFF)
endif ()
option(WAPMAP_BUILD_APP "Build the editor (requires Windows or Linux)" ${WAPMAP_BUILD_APP_DEFAULT})

if (NOT WAPMAP_BUILD_APP)
    enable_testing()
    add_subdirectory(shared)
    add_subdirectory(tests/core)
    return()
endif ()

##----------------------------------------
## Edit this to match your configuration
##----------------------------------------

##----------------------------------------
## End of manual configuration section
## try to minimize tampering with code below unless you know how CMake works

ADD_CUSTOM_TARGET(debug
  COMMAND ${CMAKE_COMMAND} -DCMAKE_BUILD_TYPE=Debug ${CMAKE_SOURCE_DIR}
  COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target all
  COMMENT "Switch CMAKE_BUILD_TYPE to Debug"
  )

ADD_CUSTOM_TARGET(release
  COMMAND ${CMAKE_COMMAND} -DCMAKE_BUILD_TYPE=Release ${CMAKE_SOURCE_DIR}
  COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target all
  COMMENT "Switch CMAKE_BUILD_TYPE to Release"
  )

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(WAPMAP_OUTPUT_DIR "${PROJECT_SOURCE_DIR}/bin/x64/$<CONFIG>")
else()
    set(WAPMAP_OUTPUT_DIR "${PROJECT_SOURCE_DIR}/bin")
endif()
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${WAPMAP_OUTPUT_DIR}")

SET(LUA_DIR "${PROJECT_SOURCE_DIR}/../lua" CACHE PATH "Lua source and build directory")
SET(LUA_LIBRARY_DIR "${LUA_DIR}" CACHE PATH "Lua library build directory")
SET(HGE_COMPAT_DIR "${PROJECT_SOURCE_DIR}/WapMap/hgecompat")
SET(CURL_DIR "${PROJECT_SOURCE_DIR}/../curl" CACHE PATH "curl source and build directory")
SET(CURL_BUILD_DIR "${CURL_DIR}/build" CACHE PATH "curl build directory")
option(WAPMAP_ENABLE_IMGUI "Enable migrated detachable ImGui panels" OFF)

include("${PROJECT_SOURCE_DIR}/cmake/Dependencies.cmake")

if(WIN32)
SET(LUA_LIB lua.lib)
SET(CURL_LIB optimized libcurl.lib debug libcurl-d.lib)
SET(OTHER_LIBS
	Version.lib Winmm.lib Ws2_32.lib Dwmapi.lib Crypt32.lib Secur32.lib
	Wldap32.lib Iphlpapi.lib Bcrypt.lib Ole32.lib Shell32.lib opengl32.lib
)
else()
    find_package(Lua 5.4 REQUIRED)
    find_package(CURL REQUIRED)
    find_package(Threads REQUIRED)
    set(LUA_LIB ${LUA_LIBRARIES})
    set(CURL_LIB CURL::libcurl)
    set(OTHER_LIBS OpenGL::GL Threads::Threads)
endif()

add_compile_definitions(WAP_MAP WAP_TOOLS $<$<CONFIG:Debug>:BUILD_DEBUG>)
if(WIN32)
    add_compile_definitions(NOMINMAX CURL_STATICLIB $<$<CONFIG:Debug>:SHOWMEMUSAGE>)
endif()

include_directories(
    "${HGE_COMPAT_DIR}/include"
    "${PROJECT_SOURCE_DIR}/incl"
    "${PROJECT_SOURCE_DIR}/shared"
)
if(WIN32)
    include_directories("${LUA_DIR}" "${CURL_DIR}/include" "${CURL_BUILD_DIR}/include")
else()
    include_directories(${LUA_INCLUDE_DIR})
endif()

add_executable(WapMap
	${HGE_COMPAT_DIR}/src/resources.cpp
	${HGE_COMPAT_DIR}/src/audio.cpp
	${HGE_COMPAT_DIR}/src/graphics.cpp
	${HGE_COMPAT_DIR}/src/system.cpp
	${HGE_COMPAT_DIR}/src/helpers/hgecolor.cpp
	${HGE_COMPAT_DIR}/src/helpers/hgefont.cpp
	${HGE_COMPAT_DIR}/src/helpers/hgerect.cpp
	${HGE_COMPAT_DIR}/src/helpers/hgesprite.cpp
	${HGE_COMPAT_DIR}/src/helpers/hgevector.cpp
	${PROJECT_SOURCE_DIR}/shared/cANI.cpp
	${PROJECT_SOURCE_DIR}/shared/cConsole.cpp
	${PROJECT_SOURCE_DIR}/shared/cInterface.cpp
	${PROJECT_SOURCE_DIR}/shared/cLang.cpp
	${PROJECT_SOURCE_DIR}/shared/commonFunc.cpp
	${PROJECT_SOURCE_DIR}/shared/cPID.cpp
	${PROJECT_SOURCE_DIR}/shared/cPieChart.cpp
	${PROJECT_SOURCE_DIR}/shared/cProgressInfo.cpp
	${PROJECT_SOURCE_DIR}/shared/cREZ.cpp
	${PROJECT_SOURCE_DIR}/shared/cSFS.cpp
	${PROJECT_SOURCE_DIR}/shared/cStateMgr.cpp
	${PROJECT_SOURCE_DIR}/shared/cWMD.cpp
	${PROJECT_SOURCE_DIR}/shared/cWWD.cpp
	${PROJECT_SOURCE_DIR}/shared/fileUtils.cpp
	${PROJECT_SOURCE_DIR}/shared/ZipLib/detail/EndOfCentralDirectoryBlock.cpp
	${PROJECT_SOURCE_DIR}/shared/ZipLib/detail/ZipCentralDirectoryFileHeader.cpp
	${PROJECT_SOURCE_DIR}/shared/ZipLib/detail/ZipGenericExtraField.cpp
	${PROJECT_SOURCE_DIR}/shared/ZipLib/detail/ZipLocalFileHeader.cpp
	${PROJECT_SOURCE_DIR}/shared/ZipLib/ZipArchive.cpp
	${PROJECT_SOURCE_DIR}/shared/ZipLib/ZipArchiveEntry.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/cTooltip.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wButton.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wCheckbox.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wComboButton.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wContainer.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wContext.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wDropDown.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wIconListbox.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wInventory.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wLabel.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wLink.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wListbox.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wProgressBar.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wRadioBut.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wScrollArea.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wSlider.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wTab.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wTabbedArea.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wTextBox.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wTextDropDown.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wTextField.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wTree.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wWin.cpp
	${PROJECT_SOURCE_DIR}/shared/gcnWidgets/wWinMgr.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/actionevent.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/basiccontainer.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/cliprectangle.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/color.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/defaultfont.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/event.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/exception.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/focusevent.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/focushandler.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/font.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/genericinput.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/graphics.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/gui.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/guichan.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/hge/hgegraphics.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/hge/hgeimage.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/hge/hgeimagefont.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/hge/hgeimageloader.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/hge/hgeinput.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/image.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/imagefont.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/inputevent.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/key.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/keyevent.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/keyinput.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/mouseevent.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/mouseinput.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/rectangle.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/selectionevent.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widget.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/button.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/checkbox.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/container.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/dropdown.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/icon.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/imagebutton.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/label.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/listbox.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/radiobutton.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/scrollarea.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/slider.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/tab.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/tabbedarea.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/textbox.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/textfield.cpp
	${PROJECT_SOURCE_DIR}/shared/guichan/widgets/window.cpp
	${PROJECT_SOURCE_DIR}/shared/HashLib/hl_md5.cpp
	${PROJECT_SOURCE_DIR}/shared/HashLib/hl_md5wrapper.cpp
	${PROJECT_SOURCE_DIR}/shared/HashLib/hl_sha1.cpp
	${PROJECT_SOURCE_DIR}/shared/HashLib/hl_sha1wrapper.cpp
	${PROJECT_SOURCE_DIR}/shared/HashLib/hl_sha256.cpp
	${PROJECT_SOURCE_DIR}/shared/HashLib/hl_sha256wrapper.cpp
	${PROJECT_SOURCE_DIR}/shared/HashLib/hl_sha2ext.cpp
	${PROJECT_SOURCE_DIR}/shared/HashLib/hl_sha384wrapper.cpp
	${PROJECT_SOURCE_DIR}/shared/HashLib/hl_sha512wrapper.cpp
	${PROJECT_SOURCE_DIR}/WapMap/bodyQuadTree.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cAppMenu.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cAppMenuNative.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cAutoUpdater.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cBrush.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cColorPicker.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cControllerIPC.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cDataController.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cFileSystem.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cInventoryController.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cMDI.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cModeMenuBar.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cMRUList.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cNativeController.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cObjectUserData.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cParallelLoop.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cPhysics.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cRulers.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cSoundPlayer.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cTextureAtlas.cpp
	${PROJECT_SOURCE_DIR}/WapMap/databanks/anims.cpp
	${PROJECT_SOURCE_DIR}/WapMap/databanks/imageSets.cpp
	${PROJECT_SOURCE_DIR}/WapMap/databanks/logics.cpp
	${PROJECT_SOURCE_DIR}/WapMap/databanks/sounds.cpp
	${PROJECT_SOURCE_DIR}/WapMap/databanks/tiles.cpp
	${PROJECT_SOURCE_DIR}/WapMap/funcConsole.cpp
	${PROJECT_SOURCE_DIR}/WapMap/globals.cpp
	${PROJECT_SOURCE_DIR}/WapMap/globlua.cpp
	${PROJECT_SOURCE_DIR}/WapMap/io/cWWDx.cpp
	${PROJECT_SOURCE_DIR}/WapMap/main.cpp
	${PROJECT_SOURCE_DIR}/WapMap/newsReader.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editAmbient.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editBreakPlank.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editCandy.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editCandyImGui.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editCheckpoint.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editCrabNest.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editCrate.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editCrumblingPeg.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editCurse.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editElevator.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editElevPath.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editEnemy.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editFloorSpike.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editHealth.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editLaser.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editProjectile.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editRope.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editShake.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editSoundTrigger.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editSpecialPowerup.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editSpringboard.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editStalactite.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editStatue.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editText.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editTogglePeg.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editTreasure.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editWallCannon.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editWarp.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/editLavaHand.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/procPickRect.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/procPickXYLockable.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objEdit/winInventoryPickbox.cpp
	${PROJECT_SOURCE_DIR}/WapMap/objQuadTree.cpp
	${PROJECT_SOURCE_DIR}/WapMap/platform/platform.cpp
	${PROJECT_SOURCE_DIR}/WapMap/rendering/cRenderableItem.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/alActionListener.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/cLayerRenderBuffer.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/clipboards.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/lmListModel.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/modeObject.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/modeTile.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/navigation.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/nativeChrome.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/procHotkeysHandle.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/rendering.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/vpCallback.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/vPort.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/winDatabase.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/winFirstRun.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/winPlaneProperties.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/dialog.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/imageDetails.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/imageImport.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/imageImportNative.cpp
	${PROJECT_SOURCE_DIR}/WapMap/cDocumentAssets.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/loadmap.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/mapshot.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/objpropImGui.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/objedit.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/objprop.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/stats.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/statsNative.cpp
	${PROJECT_SOURCE_DIR}/WapMap/vpFocusWidg.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/about.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/imgsetBrowser.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/goToCoords.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/mapProperties.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/planeProperties.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/tileProperties.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/measureOptions.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/objectToolOptions.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/objectSearchWindow.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/logicBrowser.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/mapShotOptions.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/tilePickerImGui.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/mapShotImageWriter.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/mediaBrowser.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/goToLocation.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/hotkeys.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/newMap.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/options.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/tileBrowser.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/tilePicker.cpp
	${PROJECT_SOURCE_DIR}/WapMap/wViewport.cpp
		WapMap/databanks/meta.cpp
		WapMap/databanks/meta.h
		WapMap/databanks/palettes.cpp
		WapMap/databanks/palettes.h
		WapMap/windows/paletteBrowser.cpp
		WapMap/windows/paletteBrowser.h)

if(WIN32)
    target_sources(WapMap PRIVATE
        ${HGE_COMPAT_DIR}/src/win32.cpp
        ${PROJECT_SOURCE_DIR}/WapMap/res.rc
        ${PROJECT_SOURCE_DIR}/WapMap/app.manifest)
else()
    target_sources(WapMap PRIVATE ${HGE_COMPAT_DIR}/src/desktopWindow.cpp)
endif()

if(WAPMAP_ENABLE_IMGUI)
    target_compile_definitions(WapMap PRIVATE WAPMAP_ENABLE_IMGUI)
endif()

# As in the Visual Studio project: only debug builds have a console window.
set_target_properties(WapMap PROPERTIES WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>)

target_link_libraries(WapMap
    ${LUA_LIB}
    SDL3::SDL3-static
    ${CURL_LIB}
    wapmap_zlib
    ${OTHER_LIBS}
)
if(WAPMAP_ENABLE_IMGUI)
    target_link_libraries(WapMap wapmap_imgui)
endif()

if(WIN32)
    target_link_directories(WapMap PRIVATE
        "${CURL_BUILD_DIR}/lib/$<CONFIG>"
        "${LUA_LIBRARY_DIR}/$<CONFIG>"
    )
endif()

add_custom_command(TARGET WapMap POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${PROJECT_SOURCE_DIR}/res/copy"
        "$<TARGET_FILE_DIR:WapMap>"
)

if(NOT WIN32)
    add_custom_command(TARGET WapMap POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PROJECT_SOURCE_DIR}/res/icon.png" "$<TARGET_FILE_DIR:WapMap>"
    )
endif()
