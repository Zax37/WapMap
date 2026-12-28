cmake_minimum_required(VERSION 3.10)
project(WapMap)

##----------------------------------------
## The editor itself still needs Windows and HGE. The code that reads and writes the game's files (shared/) builds
## on any system, on its own: cmake -S . -B build -DWAPMAP_BUILD_APP=OFF
##----------------------------------------

if (WIN32)
    set(WAPMAP_BUILD_APP_DEFAULT ON)
else ()
    set(WAPMAP_BUILD_APP_DEFAULT OFF)
endif ()
option(WAPMAP_BUILD_APP "Build the editor (requires Windows and HGE)" ${WAPMAP_BUILD_APP_DEFAULT})

if (NOT WAPMAP_BUILD_APP)
    enable_testing()
    add_subdirectory(shared)
    add_subdirectory(tests/core)
    return()
endif ()

##----------------------------------------
## Edit this to match your configuration
##----------------------------------------

SET( DIRECTX_SDK_DIR "C:/Program Files (x86)/Microsoft DirectX SDK (June 2010)" CACHE PATH "DirectX SDK (June 2010) directory" )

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

set(CMAKE_BINARY_DIR ${CMAKE_SOURCE_DIR}/bin)
set(EXECUTABLE_OUTPUT_PATH ${CMAKE_BINARY_DIR})
set(LIBRARY_OUTPUT_PATH ${CMAKE_BINARY_DIR})

SET(HGE_DIR "${PROJECT_SOURCE_DIR}/../hge")
SET(LUA_DIR "${PROJECT_SOURCE_DIR}/../lua")
SET(CURL_DIR "${PROJECT_SOURCE_DIR}/../curl")
SET(ZLIB_DIR "${HGE_DIR}/src/zlib-1.2.5")

SET(D3DX9_LIBS d3d9.lib
	optimized d3dx9.lib debug d3dx9d.lib
	)
SET(HGE_LIBS hge-static.lib hgehelpers.lib)
SET(LUA_LIB lua.lib)
SET(CURL_LIB optimized libcurl_imp.lib debug libcurl-d_imp.lib)
SET(ZLIB_LIB optimized zlib.lib debug zlibd.lib)
SET(OTHER_LIBS Version.lib Winmm.lib)

add_definitions(-DNOMINMAX -DWAP_MAP -DWAP_TOOLS)
if (CMAKE_BUILD_TYPE EQUAL "DEBUG")
    add_definitions(-DBUILD_DEBUG -DSHOWMEMUSAGE)
endif ()

include_directories(
    "${PROJECT_SOURCE_DIR}/incl"
    "${PROJECT_SOURCE_DIR}/shared"
    "${HGE_DIR}/include"
    "${LUA_DIR}"
    "${CURL_DIR}/include"
    "${ZLIB_DIR}"
)

link_directories(
    "${HGE_DIR}/linklib/${CMAKE_BUILD_TYPE}"
    "${CURL_DIR}/build/lib/${CMAKE_BUILD_TYPE}"
    "${LUA_DIR}/${CMAKE_BUILD_TYPE}"
	"${DIRECTX_SDK_DIR}/Lib/x86"
)


add_executable(WapMap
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
	${PROJECT_SOURCE_DIR}/WapMap/rendering/cRenderableItem.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/alActionListener.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/cLayerRenderBuffer.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/clipboards.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/lmListModel.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/modeObject.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/modeTile.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/editing_ww/navigation.cpp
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
	${PROJECT_SOURCE_DIR}/WapMap/states/loadmap.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/objedit.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/objprop.cpp
	${PROJECT_SOURCE_DIR}/WapMap/states/stats.cpp
	${PROJECT_SOURCE_DIR}/WapMap/vpFocusWidg.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/about.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/imgsetBrowser.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/goToCoords.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/goToLocation.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/hotkeys.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/newMap.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/options.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/tileBrowser.cpp
	${PROJECT_SOURCE_DIR}/WapMap/windows/tilePicker.cpp
	${PROJECT_SOURCE_DIR}/WapMap/wViewport.cpp
	${PROJECT_SOURCE_DIR}/WapMap/res.rc
	${PROJECT_SOURCE_DIR}/WapMap/app.manifest
		WapMap/databanks/meta.cpp
		WapMap/databanks/meta.h
		WapMap/databanks/palettes.cpp
		WapMap/databanks/palettes.h
		WapMap/windows/paletteBrowser.cpp
		WapMap/windows/paletteBrowser.h)

target_link_libraries(WapMap
    ${HGE_LIBS}
	${D3DX9_LIBS}
    ${LUA_LIB}
    ${CURL_LIB}
    ${ZLIB_LIB}
    ${OTHER_LIBS}
)

file(GLOB RESOURCES
	"res/copy/*"
)

file(COPY ${RESOURCES} DESTINATION ${CMAKE_BINARY_DIR})
