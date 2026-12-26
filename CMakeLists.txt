cmake_minimum_required(VERSION 3.23)
cmake_policy(SET CMP0091 NEW) # Support MSVC_RUNTIME_LIBRARY

project(EasyRPG_Editor VERSION 0.2.29
	DESCRIPTION "Editor for RPG Maker 2000/2003 games (fork of the EasyRPG Editor)"
	HOMEPAGE_URL "https://github.com/oulianov/Editor"
	LANGUAGES CXX)
if(APPLE)
	# Native macOS audio and application activation
	enable_language(OBJCXX)
endif()

# a Makefile generated here would replace the Makefile of the repository
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR AND CMAKE_GENERATOR MATCHES "Makefiles")
	message(FATAL_ERROR "Build in a folder of its own (cmake -B build), or run make. "
		"Remove the CMakeCache.txt and CMakeFiles written here.")
endif()

# ccache, when installed: a build folder compiles only what no build folder of
# this checkout (or of a worktree of it) compiled before. base_dir and hash_dir
# let the folders share. Precompiled headers are left off with it: a cached one
# names the folder it was built in, and fails once that folder is gone
option(EDITOR_CCACHE "Compile through ccache when it is installed" ON)
if(EDITOR_CCACHE AND (NOT CMAKE_CXX_COMPILER_LAUNCHER OR CMAKE_CXX_COMPILER_LAUNCHER MATCHES "(^|/)ccache$"))
	find_program(EDITOR_CCACHE_PROGRAM ccache)
	if(EDITOR_CCACHE_PROGRAM)
		set(_editor_ccache "${EDITOR_CCACHE_PROGRAM}"
			"sloppiness=time_macros,include_file_mtime,include_file_ctime"
			"base_dir=${CMAKE_SOURCE_DIR}" "hash_dir=false")
		set(CMAKE_CXX_COMPILER_LAUNCHER ${_editor_ccache})
		set(CMAKE_OBJCXX_COMPILER_LAUNCHER ${_editor_ccache})
		set(_editor_uses_ccache ON)
	endif()
endif()

set(REQUIRED_QT_VERSION "6.10.1")
# A dependency missing: where to get it (docs/Building.md)
macro(editor_find_package name)
	find_package(${name} ${ARGN} QUIET)
	if(NOT ${name}_FOUND)
		if(APPLE)
			set(_editor_hint "run builds/macos/build.sh, which builds it with the Editor")
		else()
			set(_editor_hint "use the vcpkg presets (cmake --preset vcpkg-liblcf-release)")
		endif()
		message(FATAL_ERROR "${name} was not found. To get it, ${_editor_hint}, "
			"or add its install folder to CMAKE_PREFIX_PATH. See docs/Building.md.")
	endif()
endmacro()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/builds/cmake/Modules")
include(EditorConfigureWindows)
# KDE's CMake modules: the QML module of the interface (ecm_add_qml_module)
editor_find_package(ECM ${REQUIRED_QT_VERSION})
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

# Dependencies provided by CMake Presets
option(EDITOR_FIND_ROOT_PATH_APPEND "When enabled the items from CMAKE_PREFIX_PATH are added to CMAKE_FIND_ROOT_PATH. Works around problematic CMake Toolchain files" OFF)
list(APPEND CMAKE_PREFIX_PATH "${EDITOR_PREFIX_PATH_APPEND}")
if(EDITOR_FIND_ROOT_PATH_APPEND)
	list(APPEND CMAKE_FIND_ROOT_PATH "${CMAKE_PREFIX_PATH}")
endif()

# C++23 is required
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Source Files
set(EDITOR_SOURCES
	src/common/dbstring.h
	src/common/dialog_service.cpp
	src/common/dialog_service.h
	src/common/edit_locks.cpp
	src/common/edit_locks.h
	src/common/editor_settings.cpp
	src/common/editor_settings.h
	src/common/stale_choice.h
	src/common/translations.cpp
	src/common/translations.h
	src/common/audio_backend.h
	src/common/audio_player.cpp
	src/common/audio_player.h
	src/common/audio_player_midi.cpp
	src/common/midi_synth.cpp
	src/common/midi_synth.h
	src/common/soundfont.cpp
	src/common/soundfont.h
	src/common/midi/midiprogram.h
	src/common/midi/midisequencer.cpp
	src/common/midi/midisequencer.h
	src/common/midi/midisynth.cpp
	src/common/midi/midisynth.h
	src/common/filefinder.cpp
	src/common/logging.cpp
	src/common/logging.h
	src/common/filefinder.h
	src/common/game_font.cpp
	src/common/rpg_rt_exe.cpp
	src/common/rtp_names.cpp
	src/common/rtp_names.h
	src/common/ini_file.cpp
	src/common/ini_file.h
	src/common/game_font.h
	src/common/rpg_rt_exe.h
	src/common/image_import.cpp
	src/common/image_import.h
	src/common/image_loader.cpp
	src/common/image_loader.h
	src/common/search_match.cpp
	src/common/search_match.h
	src/controller/action_catalog.cpp
	src/controller/action_catalog.h
	src/controller/database_apply.cpp
	src/controller/database_apply.h
	src/controller/editor_window.cpp
	src/controller/editor_window.h
	src/controller/event_editor_controller.cpp
	src/controller/event_editor_controller.h
	src/controller/export_controller.cpp
	src/controller/export_controller.h
	src/controller/map_tabs_controller.cpp
	src/controller/map_tabs_controller.h
	src/controller/map_tree_drop.cpp
	src/controller/map_tree_drop.h
	src/controller/project_controller.cpp
	src/controller/project_controller.h
	src/controller/shell_controller.cpp
	src/controller/shell_controller.h
	src/controller/shell_dialogs.h
	src/controller/shortcut_catalog.cpp
	src/controller/shortcut_catalog.h
	src/controller/workspace_store.cpp
	src/controller/workspace_store.h
	src/core.cpp
	src/core.h
	src/defines.h
	src/main.cpp
	src/model/animation_editor.cpp
	src/model/animation_editor.h
	src/model/animation_tools.cpp
	src/model/animation_tools.h
	src/model/autotile.cpp
	src/model/autotile.h
	src/model/battler_animation_editor.cpp
	src/model/battler_animation_editor.h
	src/model/call_command.cpp
	src/model/call_command.h
	src/model/chipset_editor.cpp
	src/model/chipset_editor.h
	src/model/command_access.h
	src/model/command_catalog.cpp
	src/model/command_catalog.h
	src/model/command_colors.cpp
	src/model/command_colors.h
	src/model/command_origin.cpp
	src/model/command_origin.h
	src/model/command_registry.cpp
	src/model/command_registry.h
	src/model/command_references.cpp
	src/model/command_references.h
	src/model/command_schema.cpp
	src/model/command_schema.h
	src/model/command_schema_dsl.cpp
	src/model/command_schema_dsl.h
	src/model/command_schema_easyrpg.cpp
	src/model/command_schema_maniac.cpp
	src/model/command_schema_rpgmaker.cpp
	src/model/command_schema_rpgmaker_map.cpp
	src/model/editor_state.cpp
	src/model/editor_state.h
	src/model/event_branches.cpp
	src/model/event_branches.h
	src/model/event_command_defaults.cpp
	src/model/event_command_defaults.h
	src/model/event_command_list.cpp
	src/model/exfont.cpp
	src/model/exfont.h
	src/model/move_route_codec.cpp
	src/model/move_route_codec.h
	src/model/move_route_model.cpp
	src/model/move_route_model.h
	src/model/event_command_list.h
	src/model/event_command_list_model.cpp
	src/model/event_command_list_model.h
	src/model/event_page_defaults.h
	src/model/experience_curve.cpp
	src/model/experience_curve.h
	src/model/export_files.cpp
	src/model/export_files.h
	src/model/export_references.cpp
	src/model/export_references.h
	src/model/game_export.cpp
	src/model/game_export.h
	src/model/file_picker_model.cpp
	src/model/file_picker_model.h
	src/model/file_sort.cpp
	src/model/file_sort.h
	src/model/launcher_download.cpp
	src/model/launcher_download.h
	src/model/player_download.cpp
	src/model/player_download.h
	src/model/editor_update.cpp
	src/model/editor_update.h
	src/model/script_link.cpp
	src/model/script_link.h
	src/model/web_player.cpp
	src/model/web_player.h
	src/model/resource_library.cpp
	src/model/resource_library.h
	src/model/audio_library.cpp
	src/model/audio_library.h
	src/model/map_document.cpp
	src/model/map_document.h
	src/model/map_document_file.cpp
	src/model/map_tools.cpp
	src/model/map_tools.h
	src/model/encounter_list_model.cpp
	src/model/encounter_list_model.h
	src/model/map_tree_model.cpp
	src/model/map_tree_model.h
	src/model/map_undo.cpp
	src/model/map_undo.h
	src/model/maniac_expression.cpp
	src/model/maniac_expression.h
	src/model/maniac_expression_list.cpp
	src/model/maniac_expression_list.h
	src/model/maniac_compat.cpp
	src/model/maniac_compat.h
	src/model/dungeon_generator.cpp
	src/model/dungeon_generator.h
	src/model/data_merge.cpp
	src/model/data_merge.h
	src/model/game_patches.cpp
	src/model/game_runner.cpp
	src/model/game_runner.h
	src/model/player_crash.cpp
	src/model/player_crash.h
	src/model/game_patches.h
	src/model/game_profile.cpp
	src/model/game_profile.h
	src/model/game_setup.cpp
	src/model/game_setup.h
	src/model/project_convert.cpp
	src/model/project_convert.h
	src/model/project.cpp
	src/model/project.h
	src/model/project_data.cpp
	src/model/project_data.h
	src/model/project_list.cpp
	src/model/project_list.h
	src/model/project_search.cpp
	src/model/project_search.h
	src/model/project_settings.cpp
	src/model/project_settings.h
	src/model/project_soundfont.cpp
	src/model/project_soundfont.h
	src/model/search_results_model.cpp
	src/model/search_results_model.h
	src/model/search_suggestions.cpp
	src/model/search_suggestions.h
	src/model/project_watcher.cpp
	src/model/project_watcher.h
	src/model/test_battle.cpp
	src/model/test_battle.h
	src/model/test_play_options.cpp
	src/model/test_play_options.h
	src/model/transparent_color.cpp
	src/model/transparent_color.h
	src/model/troop_layout.cpp
	src/model/troop_layout.h
	src/model/vocabulary_fields.cpp
	src/model/vocabulary_fields.h
	src/render/chipset_editor_painter.cpp
	src/render/chipset_editor_painter.h
	src/render/animation_clock.cpp
	src/render/animation_clock.h
	src/render/chipset_tiles.cpp
	src/render/chipset_tiles.h
	src/render/curve_painter.cpp
	src/render/curve_painter.h
	src/render/game_graphic.cpp
	src/render/game_graphic.h
	src/render/panorama.cpp
	src/render/panorama.h
	src/render/picture_cache.cpp
	src/render/picture_cache.h
	src/render/tile_atlas.cpp
	src/render/tile_atlas.h
	src/render/tile_painter.cpp
	src/render/tile_painter.h
	src/stringizer.cpp
	src/stringizer.h
	src/stringizer_easyrpg.cpp
	src/stringizer_maniac.cpp
	src/stringizer_names.cpp
	src/stringizer_p.h
	src/stringizer_rpgmaker.cpp
	src/stringizer_rpgmaker_scene.cpp
	src/qmlbinding/help.cpp
	src/qmlbinding/help.h
	src/model/database_list_data.cpp
	src/model/database_list_data.h
	src/model/enemy_graphics.cpp
	src/model/enemy_graphics.h
	src/ui/event/command_editing.cpp
	src/ui/event/command_editing.h
	src/ui/event/command_editor_checks.cpp
	src/ui/event/command_editor_lines.cpp
	src/ui/event/command_editor_lines.h
	src/ui/event/command_editor_registry.cpp
	src/ui/event/command_editor_registry.h
	src/ui/event/event_window.cpp
	src/ui/event/event_window.h
	src/ui/tools/screenshot.cpp
	src/ui/tools/screenshot.h
	src/ui/map/map_canvas_host.cpp
	src/ui/map/map_canvas_host.h
	src/ui/map/map_cursors.cpp
	src/ui/map/map_cursors.h
	src/ui/map/map_editor.cpp
	src/ui/map/map_editor.h
	src/ui/maptree/map_tree_dialogs.cpp
	src/ui/maptree/map_tree_dialogs.h
	src/ui/other/maniac_check_window.cpp
	src/ui/other/maniac_check_window.h
	src/ui/other/search_window_host.cpp
	src/ui/other/search_window_host.h
)

# The interface in QML (the module org.easyrpg.editor): its files...
set(EDITOR_QML_UI
	src/ui/commands/CallCommandEditor.qml
	src/ui/commands/ChangeActorFaceEditor.qml
	src/ui/commands/ChangeActorGraphicEditor.qml
	src/ui/commands/ChangeFaceGraphicEditor.qml
	src/ui/commands/ChangeVehicleGraphicEditor.qml
	src/ui/commands/CommandEditorWindow.qml
	src/ui/commands/CommandField.qml
	src/ui/commands/CommandRadio.qml
	src/ui/commands/CommentEditor.qml
	src/ui/commands/ConditionalBranchEditor.qml
	src/ui/commands/ConsoleEditor.qml
	src/ui/commands/ControlStringsEditor.qml
	src/ui/commands/ControlTextProcessingEditor.qml
	src/ui/commands/EnemyEncounterEditor.qml
	src/ui/commands/ErasePictureEditor.qml
	src/ui/commands/FieldRules.qml
	src/ui/commands/KeyInputProcEditor.qml
	src/ui/commands/MessageCodePopup.qml
	src/ui/commands/MessageTextArea.qml
	src/ui/commands/MoveEventEditor.qml
	src/ui/commands/OpenShopEditor.qml
	src/ui/commands/PathfinderEditor.qml
	src/ui/commands/PictureEditor.qml
	src/ui/commands/ProcessJsonEditor.qml
	src/ui/commands/RawCommandEditor.qml
	src/ui/commands/ScriptEditor.qml
	src/ui/commands/SetInterpreterFlagEditor.qml
	src/ui/commands/SchemaField.qml
	src/ui/commands/SchemaForm.qml
	src/ui/commands/SchemaRows.qml
	src/ui/commands/SchemaTools.qml
	src/ui/commands/ShowBattleAnimationEditor.qml
	src/ui/commands/ShowChoiceEditor.qml
	src/ui/commands/ShowMessageEditor.qml
	src/ui/commands/ShowStringPictureEditor.qml
	src/ui/commands/VariableOperationsEditor.qml
	src/ui/common/ArraySizeDialog.qml
	src/ui/common/ArrayTable.qml
	src/ui/common/BitCheckBox.qml
	src/ui/common/Button.qml
	src/ui/common/AudioField.qml
	src/ui/common/ButtonBox.qml
	src/ui/common/CheckBox.qml
	src/ui/common/CheckSection.qml
	src/ui/common/ColumnList.qml
	src/ui/common/ComboBox.qml
	src/ui/common/ContextMenu.qml
	src/ui/common/ContextMenuHandler.qml
	src/ui/common/Dialog.qml
	src/ui/common/DialogButton.qml
	src/ui/common/DialogWindow.qml
	src/ui/common/DownloadBar.qml
	src/ui/common/EditMenuItem.qml
	src/ui/common/EditorIcon.qml
	src/ui/common/FieldButton.qml
	src/ui/common/FileField.qml
	src/ui/common/Form.qml
	src/ui/common/FormLabel.qml
	src/ui/common/HelpWindow.qml
	src/ui/common/Label.qml
	src/ui/common/LogView.qml
	src/ui/common/MessageDialog.qml
	src/ui/common/MessageWindow.qml
	src/ui/common/Metrics.qml
	src/ui/common/Note.qml
	src/ui/common/NumberDialog.qml
	src/ui/common/Origins.qml
	src/ui/common/OriginMark.qml
	src/ui/common/OriginTag.qml
	src/ui/common/OriginTip.qml
	src/ui/common/PathField.qml
	src/ui/common/PickHint.qml
	src/ui/common/PickerData.qml
	src/ui/common/ProfileChips.qml
	src/ui/common/ProgressBar.qml
	src/ui/common/RadioButton.qml
	src/ui/common/RadioGroup.qml
	src/ui/common/RangeTag.qml
	src/ui/common/RefComboBox.qml
	src/ui/common/Section.qml
	src/ui/common/Slider.qml
	src/ui/common/SliderField.qml
	src/ui/common/TableHeader.qml
	src/ui/common/TabBar.qml
	src/ui/common/TabButton.qml
	src/ui/common/SpinBox.qml
	src/ui/common/SpriteField.qml
	src/ui/common/SystemColorComboBox.qml
	src/ui/common/TextArea.qml
	src/ui/common/TextField.qml
	src/ui/common/ToolTip.qml
	src/ui/common/ZoomButtons.qml
	src/ui/common/ZoomView.qml
	src/ui/database/ActorEasyRpgProperties.qml
	src/ui/database/ActorPage.qml
	src/ui/database/AmountForm.qml
	src/ui/database/AnimationTimingDialog.qml
	src/ui/database/AttributePage.qml
	src/ui/database/AutocompleteDialog.qml
	src/ui/database/BattleAnimation2Page.qml
	src/ui/database/BattleAnimationPage.qml
	src/ui/database/BattleCommandBoxes.qml
	src/ui/database/BattleScreenPage.qml
	src/ui/database/BattlerAnimationDialog.qml
	src/ui/database/BattlerView.qml
	src/ui/database/BitTable.qml
	src/ui/database/ChipsetPage.qml
	src/ui/database/ClassPage.qml
	src/ui/database/CommonEventPage.qml
	src/ui/database/CurveDialog.qml
	src/ui/database/DatabaseEntryListPage.qml
	src/ui/database/DatabaseEntryPage.qml
	src/ui/database/DatabasePage.qml
	src/ui/database/DatabaseWindow.qml
	src/ui/database/EasyRpgProperties.qml
	src/ui/database/EnemyActionDialog.qml
	src/ui/database/EnemyEasyRpgProperties.qml
	src/ui/database/EnemyPage.qml
	src/ui/database/ExperienceDialog.qml
	src/ui/database/ExperienceSummary.qml
	src/ui/database/FrameRange.qml
	src/ui/database/ItemEasyRpgProperties.qml
	src/ui/database/ItemPage.qml
	src/ui/database/ManiacMessageDialog.qml
	src/ui/database/MassCopyClearDialog.qml
	src/ui/database/MassModifyDialog.qml
	src/ui/database/OptionList.qml
	src/ui/database/ParameterGraphs.qml
	src/ui/database/RankRates.qml
	src/ui/database/RankTable.qml
	src/ui/database/SetUniformTerrainDialog.qml
	src/ui/database/SkillEasyRpgProperties.qml
	src/ui/database/SkillPage.qml
	src/ui/database/SkillTable.qml
	src/ui/database/StateEasyRpgProperties.qml
	src/ui/database/StatePage.qml
	src/ui/database/StringVariablePage.qml
	src/ui/database/SwitchPage.qml
	src/ui/database/System2Page.qml
	src/ui/database/SystemEasyRpgProperties.qml
	src/ui/database/SystemPage.qml
	src/ui/database/TerrainEasyRpgProperties.qml
	src/ui/database/TerrainPage.qml
	src/ui/database/TestBattleDialog.qml
	src/ui/database/TestBattlePartyView.qml
	src/ui/database/TroopPage.qml
	src/ui/database/VariablePage.qml
	src/ui/database/VocabularyPage.qml
	src/ui/event/BattleConditionDialog.qml
	src/ui/event/BattlePageEditor.qml
	src/ui/event/CommandList.qml
	src/ui/event/CommandPalette.qml
	src/ui/event/EventEditorWindow.qml
	src/ui/event/EventPageEditor.qml
	src/ui/event/MoveRouteEditor.qml
	src/ui/event/MoveRouteList.qml
	src/ui/event/RefChoice.qml
	src/ui/event/UpperTileDialog.qml
	src/ui/map/MapCanvas.qml
	src/ui/map/MapCanvasWindow.qml
	src/ui/map/MapContextMenu.qml
	src/ui/map/MapPreview.qml
	src/ui/map/Palette.qml
	src/ui/maptree/AreaBoundariesWindow.qml
	src/ui/maptree/AreaPropertiesWindow.qml
	src/ui/maptree/ChipSelectorWindow.qml
	src/ui/maptree/EncounterDialog.qml
	src/ui/maptree/EncounterTable.qml
	src/ui/maptree/GenerateDungeonWindow.qml
	src/ui/maptree/GoToMapWindow.qml
	src/ui/maptree/MapCellView.qml
	src/ui/maptree/MapLocationPicker.qml
	src/ui/maptree/MapPropertiesWindow.qml
	src/ui/maptree/MapZoomButtons.qml
	src/ui/maptree/ShiftMapWindow.qml
	src/ui/other/AboutWindow.qml
	src/ui/other/ConvertProjectWindow.qml
	src/ui/other/ExportWindow.qml
	src/ui/other/ImportImageWindow.qml
	src/ui/other/ImportProjectWindow.qml
	src/ui/other/ImportProgressWindow.qml
	src/ui/other/JukeboxWindow.qml
	src/ui/other/ManiacCheckWindow.qml
	src/ui/other/PlayerCrashWindow.qml
	src/ui/other/WhatsNewWindow.qml
	src/ui/other/NewProjectWindow.qml
	src/ui/other/OpenProjectWindow.qml
	src/ui/other/PlayerMissingWindow.qml
	src/ui/other/ProjectSettingsWindow.qml
	src/ui/other/ResourceManagerWindow.qml
	src/ui/other/RunGameWindow.qml
	src/ui/other/SearchWindow.qml
	src/ui/other/SettingsWindow.qml
	src/ui/picker/CharSetPicker.qml
	src/ui/picker/EntryPicker.qml
	src/ui/picker/FaceSetPicker.qml
	src/ui/picker/ImagePicker.qml
	src/ui/picker/MonsterPicker.qml
	src/ui/picker/MusicPicker.qml
	src/ui/picker/PickerBase.qml
	src/ui/picker/PickerList.qml
	src/ui/picker/SoundPicker.qml
	src/ui/shell/Actions.qml
	src/ui/shell/CentralArea.qml
	src/ui/shell/ControlsWindow.qml
	src/ui/shell/DatabaseControlsWindow.qml
	src/ui/shell/EventControlsWindow.qml
	src/ui/shell/MainMenuBar.qml
	src/ui/shell/MainToolBar.qml
	src/ui/shell/MapSearchField.qml
	src/ui/shell/MapTabs.qml
	src/ui/shell/MapTree.qml
	src/ui/shell/NativeMenuBar.qml
	src/ui/shell/SmokeWindow.qml
	src/ui/shell/StatusBar.qml
	src/ui/viewer/CharSetViewer.qml
	src/ui/viewer/FaceSetViewer.qml
	src/ui/viewer/FileViewerBase.qml
	src/ui/viewer/ImageViewer.qml
	src/ui/viewer/MusicViewer.qml
	src/ui/viewer/SoundViewer.qml
	src/ui/viewer/ViewerBase.qml
	src/ui/MainWindow.qml
)
# the design system: one object for all the windows
set_source_files_properties(src/ui/common/Metrics.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
# where a command or an option comes from (Maniac Patch, EasyRPG...): one for all the windows
set_source_files_properties(src/ui/common/Origins.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
# the texts and the origins of the schemas of the commands
set_source_files_properties(src/ui/commands/SchemaTools.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
list(APPEND EDITOR_SOURCES src/qmlbinding/qml_engine.cpp src/qmlbinding/qml_engine.h
	src/ui/shell/database_windows.cpp src/ui/shell/database_windows.h
	src/ui/shell/qml_shell_dialogs.cpp src/ui/shell/qml_shell_dialogs.h)

# ...and the C++ types they use: the project's data as JSON (glaze), the
# painted sprites
set(EDITOR_QML_INTERFACE
	src/qmlbinding/battler_animation_preview.cpp
	src/qmlbinding/battler_animation_preview.h
	src/qmlbinding/command_adjustments.cpp
	src/qmlbinding/command_adjustments.h
	src/qmlbinding/command_edit_session.cpp
	src/qmlbinding/command_edit_session.h
	src/qmlbinding/command_edit_session_pickers.cpp
	src/qmlbinding/command_edit_session_project.cpp
	src/qmlbinding/command_edit_session_rules.cpp
	src/qmlbinding/command_schema_view.cpp
	src/qmlbinding/command_schema_view.h
	src/qmlbinding/database_entry.cpp
	src/qmlbinding/database_entry.h
	src/qmlbinding/database_session.cpp
	src/qmlbinding/database_session.h
	src/qmlbinding/dialog_qml_types.h
	src/qmlbinding/dialog_scope.cpp
	src/qmlbinding/dialog_scope.h
	src/qmlbinding/directory_model.cpp
	src/qmlbinding/directory_model.h
	src/qmlbinding/editor_bridge.cpp
	src/qmlbinding/editor_bridge.h
	src/qmlbinding/entry_filter_model.cpp
	src/qmlbinding/entry_filter_model.h
	src/qmlbinding/given_number.cpp
	src/qmlbinding/given_number.h
	src/qmlbinding/game_qml_types.h
	src/qmlbinding/json.cpp
	src/qmlbinding/json.h
	src/qmlbinding/json_field.cpp
	src/qmlbinding/json_field.h
	src/qmlbinding/json_list_view.cpp
	src/qmlbinding/json_list_view.h
	src/qmlbinding/json_node.h
	src/qmlbinding/json_t.h
	src/qmlbinding/json_view.cpp
	src/qmlbinding/json_view.h
	src/qmlbinding/lcf_glaze.h
	src/qmlbinding/location_picker.cpp
	src/qmlbinding/location_picker.h
	src/qmlbinding/pickers.cpp
	src/qmlbinding/pickers.h
	src/qmlbinding/project_data_gadget.cpp
	src/qmlbinding/project_data_gadget.h
	src/qmlbinding/preview_image.cpp
	src/qmlbinding/profile_qml_types.h
	src/qmlbinding/preview_image.h
	src/qmlbinding/project_image_provider.cpp
	src/qmlbinding/project_image_provider.h
	src/qmlbinding/variable_expressions.cpp
	src/qmlbinding/variable_expressions.h
	src/qmlbinding/project_windows.cpp
	src/qmlbinding/project_windows.h
	src/qmlbinding/qml_dialog_service.cpp
	src/qmlbinding/qml_dialog_service.h
	src/qmlbinding/qml_host.cpp
	src/qmlbinding/qml_host.h
	src/qmlbinding/qml_player_download.cpp
	src/qmlbinding/qml_player_download.h
	src/qmlbinding/resource_qml_types.h
	src/qmlbinding/resource_windows.cpp
	src/qmlbinding/resource_windows.h
	src/qmlbinding/test_battle_model.cpp
	src/qmlbinding/test_battle_model.h
	src/qmlbinding/test_battle_party_model.cpp
	src/qmlbinding/test_battle_party_model.h
	src/qmlbinding/test_play.cpp
	src/qmlbinding/test_play.h
	src/qmlbinding/troop_editor.cpp
	src/qmlbinding/troop_editor.h
	src/qmlbinding/vocabulary_table.cpp
	src/qmlbinding/vocabulary_table.h
	src/ui/common/combo_popup_list.cpp
	src/ui/common/combo_popup_list.h
	src/ui/canvas/animation_canvas.cpp
	src/ui/canvas/animation_canvas.h
	src/ui/canvas/chipset_canvas.cpp
	src/ui/canvas/chipset_canvas.h
	src/ui/canvas/curve_canvas.cpp
	src/ui/canvas/curve_canvas.h
	src/ui/canvas/curves_bridge.cpp
	src/ui/canvas/curves_bridge.h
	src/ui/canvas/image_canvas.cpp
	src/ui/canvas/image_canvas.h
	src/ui/canvas/troop_canvas.cpp
	src/ui/canvas/troop_canvas.h
	src/ui/canvas/zoom_image_view.cpp
	src/ui/canvas/zoom_image_view.h
	src/ui/event/battle_page.cpp
	src/ui/event/battle_page.h
	src/ui/event/call_command_link.cpp
	src/ui/event/call_command_link.h
	src/ui/event/command_list_editor.cpp
	src/ui/event/command_list_editor.h
	src/ui/event/event_qml_types.h
	src/ui/event/event_tools.cpp
	src/ui/event/event_tools.h
	src/ui/map/map_events_item.cpp
	src/ui/map/map_events_item.h
	src/ui/map/map_item_support.h
	src/ui/map/map_layer_item.cpp
	src/ui/map/map_layer_item.h
	src/ui/map/map_overlay_item.cpp
	src/ui/map/map_overlay_item.h
	src/ui/map/map_panorama_item.cpp
	src/ui/map/map_panorama_item.h
	src/ui/map/map_qml_types.h
	src/ui/map/map_texture_cache.cpp
	src/ui/map/map_texture_cache.h
	src/ui/map/tile_palette.cpp
	src/ui/map/tile_palette.h
	src/ui/maptree/map_tree_forms.cpp
	src/ui/maptree/map_tree_forms.h
	src/ui/maptree/maptree_qml_types.h
	src/ui/picker/charset_painted_item.cpp
	src/ui/picker/charset_painted_item.h
	src/ui/picker/faceset_painted_item.cpp
	src/ui/picker/faceset_painted_item.h
	src/ui/picker/monster_painted_item.cpp
	src/ui/picker/monster_painted_item.h
	src/ui/picker/sprite_painted_item.cpp
	src/ui/picker/sprite_painted_item.h
	src/ui/shell/platform_menu.cpp
	src/ui/shell/platform_menu.h
	src/ui/shell/qml_shell.cpp
	src/ui/shell/qml_shell.h
	src/ui/shell/shell_qml_types.h
)
# The reflection of the data by glaze (JsonT), slow to compile: built once
# for the Editor and the tests
set(EDITOR_JSON_TYPES
	src/qmlbinding/json_internals/json_node_impl.h
	src/qmlbinding/json_internals/json_t_database.cpp
	src/qmlbinding/json_internals/json_t_impl.h
	src/qmlbinding/json_internals/json_t_map.cpp
	src/qmlbinding/json_internals/json_t_mapinfo.cpp
	src/qmlbinding/json_internals/json_t_treemap.cpp
)

# Dependencies
set(QT_NO_PRIVATE_MODULE_WARNING ON)
find_package(Qt6 ${REQUIRED_QT_VERSION} CONFIG REQUIRED COMPONENTS
	Core Concurrent Multimedia Gui Svg Network GuiPrivate
	Qml Quick QuickControls2 QuickPrivate Test)
find_package(Qt6LinguistTools CONFIG QUIET)
find_package(ZLIB REQUIRED)
# The QML interface: KDE's Kirigami with its Breeze style, the docks of
# KDDockWidgets, and glaze for the project data as JSON (as upstream)
editor_find_package(glaze)
editor_find_package(KF6 6.0 COMPONENTS Kirigami)
editor_find_package(QQC2BreezeStyle)
find_package(KDBindings QUIET) # only required by the static build
editor_find_package(KDDockWidgets-qt6)

qt_standard_project_setup(
	REQUIRES "${REQUIRED_QT_VERSION}"
)

# The core of the Editor, without its interface: the project and its data,
# the editing logic (model, controllers) and the drawing of the tiles,
# which the tests use too: it is built without Qt Quick
set(EDITOR_CORE_SOURCES ${EDITOR_SOURCES})
set(EDITOR_CORE_REGEX "^src/(model|common|render|controller)/|^src/(core|stringizer(_[a-z_]+)?|defines)\\.")
list(FILTER EDITOR_CORE_SOURCES INCLUDE REGEX "${EDITOR_CORE_REGEX}")
list(FILTER EDITOR_SOURCES EXCLUDE REGEX "${EDITOR_CORE_REGEX}")
qt_add_library(editor_core STATIC ${EDITOR_CORE_SOURCES})
# Where the Editor looks for its new versions (Help > Check for Updates, the
# Settings): the latest release of a GitHub repository; empty: never.
# EDITOR_UPDATE_FEED, in the environment, replaces it (mirrors, tests)
set(EDITOR_UPDATE_REPOSITORY "oulianov/Editor" CACHE STRING
	"GitHub repository (owner/name) whose latest release updates the Editor; empty disables update checks")
set_source_files_properties(src/model/editor_update.cpp PROPERTIES
	COMPILE_DEFINITIONS EDITOR_UPDATE_REPOSITORY="${EDITOR_UPDATE_REPOSITORY}"
	SKIP_PRECOMPILE_HEADERS ON)
set_target_properties(editor_core PROPERTIES AUTOMOC ON)
target_include_directories(editor_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(editor_core PUBLIC
	ZLIB::ZLIB
	Qt6::Gui
	Qt6::Core
	Qt6::Concurrent
	Qt6::Multimedia
	Qt6::Network
	Qt6::Svg
)
if(MSVC)
	target_compile_options(editor_core PRIVATE /utf-8)
	target_compile_definitions(editor_core PUBLIC NOMINMAX)
endif()
if(APPLE)
	# audio of the Jukebox and the pickers: Apple's audio engine, with MIDI;
	# the Player brought to the front when a test play starts; the order of
	# the application menu
	target_sources(editor_core PRIVATE src/common/audio_player_mac.mm src/model/game_runner_mac.mm src/ui/shell/platform_menu_mac.mm)
	set_source_files_properties(src/common/audio_player_mac.mm src/model/game_runner_mac.mm src/ui/shell/platform_menu_mac.mm
		PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
	target_link_libraries(editor_core PUBLIC "-framework AVFoundation" "-framework AudioToolbox" "-framework Foundation" "-framework AppKit")
endif()
if(WIN32)
	# MIDI on the MIDI device of Windows (its GS Wavetable Synth), as EasyRPG Player
	target_sources(editor_core PRIVATE src/common/midiout_device_win32.cpp src/common/midiout_device_win32.h)
	target_link_libraries(editor_core PUBLIC winmm)
	# the soundfonts: FluidSynth built in (vcpkg's, static; vcpkg.json), as
	# Windows has no FluidSynth of its own. Required with vcpkg (the packages);
	# without it the Editor plays MIDI with the GS Wavetable Synth only
	if(VCPKG_TOOLCHAIN)
		find_package(FluidSynth CONFIG REQUIRED)
	else()
		find_package(FluidSynth CONFIG QUIET)
	endif()
	if(FluidSynth_FOUND)
		target_link_libraries(editor_core PUBLIC FluidSynth::libfluidsynth)
		target_compile_definitions(editor_core PRIVATE EDITOR_FLUIDSYNTH_LINKED)
		message(STATUS "Soundfonts: FluidSynth ${FluidSynth_VERSION}, built in")
	else()
		message(WARNING "FluidSynth was not found: this Editor cannot play soundfonts (use the vcpkg presets)")
	endif()
endif()
if(NOT MSVC)
	# EasyRPG Player's FM synthesizer (MIDI where Qt Multimedia has none), kept as it is
	set_source_files_properties(src/common/midi/midisynth.cpp PROPERTIES COMPILE_OPTIONS "-Wno-deprecated-enum-float-conversion")
endif()

# The JsonT types of the QML binding (the Editor and the binding test)
add_library(editor_json_types OBJECT ${EDITOR_JSON_TYPES})
set_target_properties(editor_json_types PROPERTIES AUTOMOC OFF)
target_include_directories(editor_json_types PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/qmlbinding)
target_link_libraries(editor_json_types PRIVATE editor_core Qt6::Qml glaze::glaze)
if(MSVC)
	target_compile_options(editor_json_types PRIVATE /utf-8 /bigobj)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang$")
	# the template recursion of glaze over the database
	target_compile_options(editor_json_types PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-fbracket-depth=1024>")
endif()

# Executable
if(APPLE)
	# Do not code sign
	set(CMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_REQUIRED "NO")
	set(CMAKE_XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY "")
	set(CMAKE_XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "org.easyrpg.editor")

	# App Icon
	set(EDITOR_BUNDLE_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/app/Editor.icns")
	set_source_files_properties(${EDITOR_BUNDLE_ICON} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")

	set(EXE_NAME "EasyRPG-Editor.app")
	set(EXE_OUTPUT_NAME "EasyRPG Editor")
	qt_add_executable(${EXE_NAME} MACOSX_BUNDLE "src/main.cpp" ${EDITOR_SOURCES} ${EDITOR_BUNDLE_ICON} MANUAL_FINALIZATION)
	set_target_properties(${EXE_NAME} PROPERTIES MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/resources/app/Info.plist.in")
	set_target_properties(${EXE_NAME} PROPERTIES OUTPUT_NAME ${EXE_OUTPUT_NAME})
	# the name of the app menu on macOS
	set_target_properties(${EXE_NAME} PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME ${EXE_OUTPUT_NAME})
	set_target_properties(${EXE_NAME} PROPERTIES
		MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
		MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION})
else()
	# Executable
	set(EXE_NAME ${PROJECT_NAME})
	qt_add_executable(${EXE_NAME} WIN32 "src/main.cpp" ${EDITOR_SOURCES} MANUAL_FINALIZATION)
	if(WIN32)
		# Open console for Debug builds
		if(CMAKE_BUILD_TYPE MATCHES "Debug")
			set_target_properties(${EXE_NAME} PROPERTIES WIN32_EXECUTABLE FALSE)
		endif()
		set_target_properties(${EXE_NAME} PROPERTIES OUTPUT_NAME "Editor")
		# Add icon
		target_sources(${EXE_NAME} PRIVATE "resources/Resources.rc")
		# Set Visual Studio startup project
		set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT ${EXE_NAME})
	else()
		set_target_properties(${EXE_NAME} PROPERTIES OUTPUT_NAME "easyrpg-editor")
	endif()
endif()

if(MSVC)
	# the sources are UTF-8 (the symbols and the translations in the texts),
	# and std::min / std::max are not the macros of windows.h
	target_compile_options(${EXE_NAME} PRIVATE /utf-8)
	target_compile_definitions(${EXE_NAME} PRIVATE NOMINMAX)
	# the reflection of the whole database by glaze
	target_compile_options(${EXE_NAME} PRIVATE /bigobj)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang$")
	# the template recursion of glaze over the database
	target_compile_options(${EXE_NAME} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-fbracket-depth=1024>")
endif()
if(CMAKE_BUILD_TYPE MATCHES "Debug")
	# the QML debugger (Qt Creator)
	target_compile_definitions(${EXE_NAME} PRIVATE QT_QML_DEBUG=1)
endif()

# Qt Quick and the database of liblcf, which most files include: parsed
# once for all of them
option(EDITOR_PRECOMPILE_HEADERS "Precompile the Qt and liblcf headers (faster builds, unless ccache is used)" ON)
if(EDITOR_PRECOMPILE_HEADERS AND NOT _editor_uses_ccache)
	target_precompile_headers(${EXE_NAME} PRIVATE
		"$<$<COMPILE_LANGUAGE:CXX>:<QtQuick$<ANGLE-R>>"
		"$<$<COMPILE_LANGUAGE:CXX>:<lcf/rpg/database.h$<ANGLE-R>>")
	target_precompile_headers(editor_core PRIVATE
		"$<$<COMPILE_LANGUAGE:CXX>:<QtGui$<ANGLE-R>>"
		"$<$<COMPILE_LANGUAGE:CXX>:<lcf/rpg/database.h$<ANGLE-R>>")
	# a function of it is named like Qt's emit macro
	set_source_files_properties(src/model/maniac_expression.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
endif()

# Include directories
target_include_directories(${EXE_NAME}
	PUBLIC
		${CMAKE_CURRENT_SOURCE_DIR}/src
		# the headers of the QML types, for the type registration of the module
		${CMAKE_CURRENT_SOURCE_DIR}/src/qmlbinding
		${CMAKE_CURRENT_SOURCE_DIR}/src/ui/canvas
		${CMAKE_CURRENT_SOURCE_DIR}/src/ui/common
		${CMAKE_CURRENT_SOURCE_DIR}/src/ui/event
		${CMAKE_CURRENT_SOURCE_DIR}/src/ui/map
		${CMAKE_CURRENT_SOURCE_DIR}/src/ui/maptree
		${CMAKE_CURRENT_SOURCE_DIR}/src/ui/other
		${CMAKE_CURRENT_SOURCE_DIR}/src/ui/picker
		${CMAKE_CURRENT_SOURCE_DIR}/src/ui/shell
	INTERFACE
		$<BUILD_INTERFACE:${AUTOGEN_INCLUDE_DIR}>
)

# IDE source grouping
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/src" PREFIX "Editor" FILES ${EDITOR_SOURCES})

# Add autogen include dirs to include path, otherwise the includes are not found
# when used in the header (via https://stackoverflow.com/q/44746308/)
get_property(_isMultiConfig GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(_isMultiConfig)
	set(AUTOGEN_INCLUDE_DIR ${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}_autogen/include_$<CONFIG>)
else()
	set(AUTOGEN_INCLUDE_DIR ${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}_autogen/include)
endif()

# Qt Magic
set_target_properties(${EXE_NAME} PROPERTIES
	AUTOMOC ON
	AUTORCC ON # Enable resource compiler for exe
)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# The QML module: every file at its root, whatever its folder
include(ECMQmlModule)
# where the QML modules of KDE (Kirigami, Breeze) are under each prefix:
# ECM gives them to qmllint and qmlimportscanner
if(NOT DEFINED KDE_INSTALL_QMLDIR)
	set(KDE_INSTALL_QMLDIR "lib/qml")
endif()
ecm_add_qml_module(${EXE_NAME}
	URI "org.easyrpg.editor"
	VERSION 1.0
	GENERATE_PLUGIN_SOURCE
	SOURCES
		${EDITOR_QML_INTERFACE}
)
ecm_target_qml_sources(${EXE_NAME}
	SOURCES ${EDITOR_QML_UI}
)
# the title bars, frames, separators and backgrounds of the docks: loaded by their URL
# for KDDockWidgets (qml_engine.cpp), apart from the types of the module,
# whose bases (in KDDockWidgets' resources) qmllint does not know
set(EDITOR_DOCK_QML src/ui/shell/DockTitleBar.qml src/ui/shell/DockGroup.qml src/ui/shell/DockSeparator.qml
	src/ui/shell/DockBackground.qml)
set_source_files_properties(${EDITOR_DOCK_QML} PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE)
ecm_target_qml_sources(${EXE_NAME}
	SOURCES ${EDITOR_DOCK_QML}
	PATH kddockwidgets
)

# qmllint on every QML file of the module, part of the build: what cannot work
# (a member its type does not have, a name found nowhere...) stops it. Qt's own
# target ${EXE_NAME}_qmllint only prints; its arguments (the import paths) are
# read here from the response file it writes. On by default where it is known
# to find every module: the static Kirigami of vcpkg (Linux, Windows) is untried
option(EDITOR_QMLLINT "Stop the build when qmllint finds a mistake in the QML files" ${APPLE})
if(EDITOR_QMLLINT)
	set(_qmllint_errors)
	foreach(_category access-singleton-via-object alias-cycle duplicate-property-binding duplicated-name
			import incompatible-type inheritance-cycle missing-enum-entry missing-property missing-type
			non-list-property property-override read-only-property required signal-handler-parameters
			uncreatable-type unqualified unresolved-alias unresolved-type)
		list(APPEND _qmllint_errors --${_category} error)
	endforeach()
	get_target_property(_qmllint_files ${EXE_NAME} QT_QML_LINT_FILES)
	get_target_property(_qmllint_types ${EXE_NAME} QT_QML_MODULE_PLUGIN_TYPES_FILE)
	get_target_property(_qmllint_module ${EXE_NAME} QT_QML_MODULE_OUTPUT_DIRECTORY)
	set(_qmllint_dir "${CMAKE_CURRENT_BINARY_DIR}/qmllint")
	file(MAKE_DIRECTORY "${_qmllint_dir}")
	# the types are written again with any header of the Editor: linted again
	# only when they changed
	add_custom_command(OUTPUT "${_qmllint_dir}/module.qmltypes"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_qmllint_types}" "${_qmllint_dir}/module.qmltypes"
		DEPENDS "${_qmllint_types}"
		VERBATIM)
	set(_qmllint_rsp "${CMAKE_CURRENT_BINARY_DIR}/.rcc/qmllint/${EXE_NAME}.rsp")
	add_custom_command(OUTPUT "${_qmllint_dir}/passed.stamp"
		COMMAND Qt6::qmllint ${_qmllint_errors} "@${_qmllint_rsp}"
		COMMAND ${CMAKE_COMMAND} -E touch "${_qmllint_dir}/passed.stamp"
		DEPENDS ${_qmllint_files} "${_qmllint_rsp}" "${_qmllint_dir}/module.qmltypes" "${_qmllint_module}/qmldir"
		WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
		COMMENT "Checking the QML files (qmllint)"
		VERBATIM)
	add_custom_target(${EXE_NAME}_qmlcheck ALL DEPENDS "${_qmllint_dir}/passed.stamp")
	# the types and the QML files of the module where qmllint looks for them
	add_dependencies(${EXE_NAME}_qmlcheck ${EXE_NAME}_qmltyperegistration)
	foreach(_target ${EXE_NAME}_tooling ${EXE_NAME}_copy_qml)
		if(TARGET ${_target})
			add_dependencies(${EXE_NAME}_qmlcheck ${_target})
		endif()
	endforeach()
endif()

# liblcf: the submodule lib/liblcf (git clone --recursive, or git submodule
# update --init), a liblcf with the Maniac Patch support, built with the
# Editor whenever it is checked out. When it is not: EDITOR_BUILD_LIBLCF
# checks it out; OFF takes the liblcf of the system instead, which deletes
# on save the data of the Maniac Patch it does not know
set(LIBLCF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lib/liblcf")
option(EDITOR_BUILD_LIBLCF "Check out the submodule lib/liblcf when it is missing (OFF: use the liblcf of the system instead)" ON)

if(EDITOR_BUILD_LIBLCF AND NOT EXISTS "${LIBLCF_PATH}/CMakeLists.txt")
	find_package(Git)
	if(GIT_FOUND AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
		message(STATUS "Checking out the submodule lib/liblcf")
		execute_process(COMMAND "${GIT_EXECUTABLE}" submodule update --init lib/liblcf
			WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
	endif()
	if(NOT EXISTS "${LIBLCF_PATH}/CMakeLists.txt")
		message(FATAL_ERROR "The submodule lib/liblcf is not checked out: run "
			"git submodule update --init (or clone with --recursive). See docs/Building.md.")
	endif()
endif()

if(EXISTS "${LIBLCF_PATH}/CMakeLists.txt")
	# liblcf is built as part of this cmake file
	list(APPEND CMAKE_MODULE_PATH "${LIBLCF_PATH}/builds/cmake/Modules")

	option(BUILD_SHARED_LIBS "Not used. Supresses CMP0077 in liblcf" ON)

	# Always build static liblcf and do not install it
	function(add_liblcf)
		set(BUILD_SHARED_LIBS OFF)
		set(LIBLCF_ENABLE_INSTALL OFF)
		add_subdirectory(${LIBLCF_PATH})
	endfunction()
	add_liblcf()
	if(APPLE)
		# liblcf's vsprintf, deprecated by Apple's SDK: not ours to change
		target_compile_options(lcf PRIVATE -Wno-deprecated-declarations)
	endif()
	set(EDITOR_LCF_TARGET lcf)
	target_link_libraries(editor_core PUBLIC lcf)
else()
	# Use system package
	message(WARNING "lib/liblcf is not checked out: the liblcf of the system is used. "
		"It deletes on save the data of the Maniac Patch it does not know.")
	find_package(liblcf REQUIRED)
	set(EDITOR_LCF_TARGET liblcf::liblcf)
	target_link_libraries(editor_core PUBLIC liblcf::liblcf)
endif()

# Libraries
# shown in About
target_compile_definitions(${EXE_NAME} PRIVATE EDITOR_VERSION="${PROJECT_VERSION}")
target_link_libraries(${EXE_NAME} PRIVATE
	editor_core
	editor_json_types
	ZLIB::ZLIB
	Qt6::Gui
	Qt6::Core
	Qt6::Concurrent
	Qt6::Multimedia
	Qt6::Network
	Qt6::Svg
	Qt6::Qml
	Qt6::Quick
	Qt6::QuickPrivate
	Qt6::QuickControls2
	glaze::glaze
	KDAB::kddockwidgets
	KF6::KirigamiPlatform
)

# Kirigami and Breeze built as static libraries (vcpkg, on Linux and Windows):
# their QML plugins are linked in by hand. KF6::Kirigami brings the resources
# of Kirigami's styles, among them styles/org.kde.desktop/Theme.qml, the
# colours of Kirigami.Theme (the system palette; see main.cpp)
get_target_property(KIRIGAMI_TYPE KF6::Kirigami TYPE)
if(KIRIGAMI_TYPE STREQUAL "STATIC_LIBRARY")
	target_link_libraries(${EXE_NAME} PRIVATE
		KF6::Kirigami
		KF6Kirigamiplugin
		KF6KirigamiTemplatesplugin
		KF6KirigamiDialogsplugin
		KF6KirigamiDelegatesplugin
		KF6KirigamiLayoutsplugin
		KF6KirigamiLayoutsPrivateplugin
		KF6KirigamiPrimitivesplugin
		KF6KirigamiPrivateplugin
		KF6KirigamiPolyfillplugin
	)
endif()
get_target_property(BREEZE_TYPE org.kde.breeze TYPE)
if(BREEZE_TYPE STREQUAL "STATIC_LIBRARY")
	target_link_libraries(${EXE_NAME} PRIVATE BreezeStyle BreezeImpl)
endif()
qt_import_qml_plugins(${EXE_NAME})

# Kirigami and Breeze outside Qt's folders (built for this Qt by
# builds/macos/build.sh): where the Editor finds their QML modules and the
# Kirigami platform plugin when it runs from its build folder. A packaged
# Editor has them inside (macdeployqt, the deploy script)
get_target_property(KIRIGAMI_LIBRARY KF6::Kirigami LOCATION)
if(KIRIGAMI_LIBRARY)
	get_filename_component(KIRIGAMI_LIBDIR "${KIRIGAMI_LIBRARY}" DIRECTORY)
	if(EXISTS "${KIRIGAMI_LIBDIR}/qml/org/kde/kirigami")
		target_compile_definitions(${EXE_NAME} PRIVATE
			EDITOR_KDE_QML_DIR="${KIRIGAMI_LIBDIR}/qml"
			EDITOR_KDE_PLUGIN_DIR="${KIRIGAMI_LIBDIR}/plugins")
	endif()
endif()


# Add resources
target_sources(${EXE_NAME} PRIVATE "resources/Resources.qrc")

# Script runner (--script, docs/Automation.adoc), for tests and screenshots
target_sources(${EXE_NAME} PRIVATE src/ui/tools/automation.cpp src/ui/tools/automation.h
	src/ui/tools/automation_commands.h
	src/ui/tools/automation_checks.cpp
	src/ui/tools/automation_diagnostics.cpp
	src/ui/tools/automation_dialogs.cpp
	src/ui/tools/automation_dungeon.cpp
	src/ui/tools/automation_game.cpp
	src/ui/tools/automation_project.cpp
	src/ui/tools/automation_window.cpp
	src/ui/tools/automation_quick_commands.cpp src/ui/tools/automation_quick_commands.h
	src/ui/tools/automation_quick_controls.cpp
	src/ui/tools/automation_quick_driver.cpp src/ui/tools/automation_quick_driver.h
	src/ui/tools/automation_quick_expect.cpp
	src/ui/tools/automation_quick_input.cpp
	src/ui/tools/automation_quick_items.cpp src/ui/tools/automation_quick_items.h
	src/ui/tools/automation_quick_layout.cpp
	src/ui/tools/automation_quick_map.cpp src/ui/tools/automation_quick_map.h
	src/ui/tools/automation_quick_map_commands.cpp
	src/ui/tools/automation_quick_palette.cpp
	src/ui/tools/automation_quick_screenshots.cpp
	src/ui/tools/automation_quick_views.cpp)
# wheel: trackpad events injected like the platform's
target_link_libraries(${EXE_NAME} PRIVATE Qt6::GuiPrivate)

# Test: the Editor starts on the test game and shows it (tests/startup.txt)
enable_testing()
set(EDITOR_TEST_PROJECT "" CACHE PATH "Game the start-up test opens (TestGame-2003 of https://github.com/EasyRPG/TestGame)")
if(EDITOR_TEST_PROJECT)
	add_test(NAME startup
		COMMAND $<TARGET_FILE:${EXE_NAME}> --script ${CMAKE_CURRENT_SOURCE_DIR}/tests/startup.txt ${EDITOR_TEST_PROJECT}
		WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
	set_tests_properties(startup PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)
endif()

# Translations
if(TARGET Qt6::lrelease)
	set(TRANSLATION_SOURCES
		translations/editor_de.ts
		translations/editor_fr.ts
		translations/editor_ja.ts
		translations/editor_zh_CN.ts
	)
	set(TRANSLATION_RES ${CMAKE_CURRENT_BINARY_DIR}/translations/editor.qrc)
	configure_file(translations/editor.qrc ${TRANSLATION_RES} COPYONLY)
	set_source_files_properties(${TRANSLATION_SOURCES} PROPERTIES
		OUTPUT_LOCATION "translations")
	qt_add_translation(EDITOR_TRANSLATIONS ${TRANSLATION_SOURCES}
		OPTIONS -compress -nounfinished -removeidentical)
	target_sources(${EXE_NAME} PRIVATE ${TRANSLATION_RES} ${EDITOR_TRANSLATIONS})
	# the texts without a translation (builds/translations.py; the files are
	# kept by hand: lupdate would rewrite them)
	find_package(Python3 COMPONENTS Interpreter QUIET)
	if(Python3_Interpreter_FOUND AND TARGET Qt6::lupdate)
		add_custom_target(translations
			COMMAND ${CMAKE_COMMAND} -E env "LUPDATE=$<TARGET_FILE:Qt6::lupdate>"
				${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/builds/translations.py check
			WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
			COMMENT "Checking the translations..."
			VERBATIM)
	endif()
else()
	message(STATUS "Disabling translation support")
endif()

qt_finalize_target(${EXE_NAME})

# Installation
include(GNUInstallDirs)

if(APPLE)
	install(TARGETS ${EXE_NAME}
		BUNDLE DESTINATION .
		RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
	)
else()
	install(TARGETS ${EXE_NAME}
		RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
	)
	if(UNIX)
		# Install desktop entry and icon
		install(FILES resources/unix/easyrpg-editor.desktop
			DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
		# legacy path, remove 2030 :)
		install(FILES resources/app/easyrpg.png
			DESTINATION ${CMAKE_INSTALL_DATADIR}/pixmaps
			RENAME easyrpg-editor.png)
		# the icons are made by builds/icons/make-editor-icon.py
		install(FILES resources/app/easyrpg.png
			DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/48x48/apps
			RENAME easyrpg-editor.png)
		foreach(ICON_SIZE 16 24 32 64 128 256 512)
			install(FILES resources/app/icons/easyrpg-editor-${ICON_SIZE}.png
				DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${ICON_SIZE}x${ICON_SIZE}/apps
				RENAME easyrpg-editor.png)
		endforeach()
		# FIXME: Fill appdata file
		#install(FILES resources/unix/easyrpg-editor.appdata.xml
		#	DESTINATION ${CMAKE_INSTALL_DATADIR}/appdata)
	endif()
endif()

# Generate a deployment script to be executed at install time
if(WIN32 OR APPLE)
	# The script fails on Linux currently
	# On macOS the generated app does not run due to unsigned plugins
	qt_generate_deploy_qml_app_script(
		TARGET ${EXE_NAME}
		OUTPUT_SCRIPT deploy_script
	)
	install(SCRIPT ${deploy_script})
endif()

if(WIN32)
	# Environment for the MSVC Debugger
	set_target_properties(${EXE_NAME}
		PROPERTIES VS_DEBUGGER_ENVIRONMENT
			"PATH=$ENV{Qt6_Path}/bin;%PATH%"
	)

	# Other dev environments
	configure_file("builds/cmake/setup_env.cmd.in" "setup_env.cmd")
	message(STATUS "When not using Visual Studio for development run setup_env.cmd to configure the environment")
endif()
