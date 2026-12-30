cmake_minimum_required(VERSION 3.20)
project(txrd2r CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# iPhone (docs/dev/IOS.md): cmake -G Xcode -DCMAKE_SYSTEM_NAME=iOS, or tools/make_ios_project.sh. Only the app is built.
if(IOS)
    enable_language(C OBJC OBJCXX)
    set(CMAKE_OBJCXX_STANDARD 20)
    set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
    set(TXRD2R_IOS_TEAM "" CACHE STRING "Apple developer team that signs the iPhone app; empty: chosen in Xcode")
    set(TXRD2R_IOS_ICON "" CACHE FILEPATH "A 1024x1024 PNG without transparency to use as the app's icon; empty: the project's own")
    set(TXRD2R_IOS_BUNDLE_ID "org.txrd2r.game" CACHE STRING "The iPhone app's identifier; Apple wants one nobody else has used")
endif()

# Mac app (docs/dev/MAC.md): the target txrd2r_app, or tools/make_mac_app.sh.
if(APPLE AND NOT IOS)
    set(TXRD2R_MAC_ICON "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/ios/Assets.xcassets/AppIcon.appiconset/icon.png" CACHE FILEPATH "A square PNG for the Mac app's icon")
    set(TXRD2R_MAC_SIGN "-" CACHE STRING "Who signs the Mac app, as codesign takes it; -: nobody")
endif()

option(TXRD2R_BUILD_APP "Build the game itself (needs SDL3; fetched from GitHub if not installed)" ON)

# Warnings for our own code only (third-party code such as SDL is built with its own flags).
add_library(txrd2r_warnings INTERFACE)
if(MSVC)
    target_compile_options(txrd2r_warnings INTERFACE /W4 /permissive- /utf-8)
else()
    target_compile_options(txrd2r_warnings INTERFACE -Wall -Wextra -Wpedantic)
endif()

# Core: disc, formats, VFS. No SDL, so tools and unit tests build anywhere.
add_library(txrd2r_core STATIC
    src/base/checksum.cpp
    src/base/ee_math.cpp
    src/base/file.cpp
    src/base/png.cpp
    src/base/sha1.cpp
    src/physics/car_drive_line.cpp
    src/physics/car_engine.cpp
    src/physics/car_set_up.cpp
    src/physics/car_step.cpp
    src/physics/car_tyres.cpp
    src/physics/car_wheels.cpp
    src/physics/car_contact.cpp
    src/physics/hull.cpp
    src/physics/rigid_body.cpp
    src/physics/vector.cpp
    src/disc/build_archive.cpp
    src/disc/disc_id.cpp
    src/disc/elf.cpp
    src/disc/exe_image.cpp
    src/disc/iso9660.cpp
    src/formats/anim.cpp
    src/formats/car_db.cpp
    src/formats/car_model.cpp
    src/formats/font.cpp
    src/formats/gs_memory.cpp
    src/formats/mpeg2.cpp
    src/formats/course.cpp
    src/formats/post_course.cpp
    src/formats/prize.cpp
    src/formats/race_table.cpp
    src/formats/rival_course.cpp
    src/formats/pack.cpp
    src/formats/parking_lot.cpp
    src/formats/pss.cpp
    src/formats/screen.cpp
    src/formats/sound_bank.cpp
    src/formats/music.cpp
    src/formats/sequence.cpp
    src/formats/number_plate.cpp
    src/formats/car_stickers.cpp
    src/formats/text.cpp
    src/formats/tim2.cpp
    src/formats/ucl.cpp
    src/audio/menu_sound.cpp
    src/input/key_bindings.cpp
    src/input/menu_code.cpp
    src/input/touch.cpp
    src/menu/cursor.cpp
    src/menu/key_pictures.cpp
    src/menu/keyboard_picture.cpp
    src/menu/fps_counter.cpp
    src/menu/line_letters.cpp
    src/menu/metric_pictures.cpp
    src/menu/option_pictures.cpp
    src/menu/option_menu.cpp
    src/menu/rimmed_text.cpp
    src/menu/tap_targets.cpp
    src/menu/touch_pictures.cpp
    src/save/autosave.cpp
    src/save/memcard.cpp
    src/save/ps2_card_image.cpp
    src/save/save_state.cpp
    src/save/system_data.cpp
    src/save/system_data_job.cpp
    src/net/peer_link.cpp
    src/net/rollback.cpp
    src/net/room_code.cpp
    src/net/udp_socket.cpp
    src/render/car_scene.cpp
    src/render/course_scene.cpp
    src/render/course_sight.cpp
    src/render/graphics.cpp
    src/render/picture_clock.cpp
    src/render/smaller_pictures.cpp
    src/render/soft_raster.cpp
    src/vfs/vfs.cpp
)
target_include_directories(txrd2r_core PUBLIC src)
find_package(Threads REQUIRED)
target_link_libraries(txrd2r_core PUBLIC txrd2r_warnings Threads::Threads) # the software car renderer runs in bands
if(WIN32)
    target_link_libraries(txrd2r_core PUBLIC ws2_32 iphlpapi) # src/net/udp_socket.cpp
endif()

if(NOT IOS)
add_executable(txrd2rtool tools/txrd2rtool/main.cpp)
target_link_libraries(txrd2rtool PRIVATE txrd2r_core)

add_executable(txrd2r_tests
    tests/test_main.cpp
    tests/test_base.cpp
    tests/test_ucl.cpp
    tests/test_car_db.cpp
    tests/test_car_model.cpp
    tests/test_prize.cpp
    tests/test_disc.cpp
    tests/test_tim2.cpp
    tests/test_gs_memory.cpp
    tests/test_screen.cpp
    tests/test_font_text.cpp
    tests/test_anim.cpp
    tests/test_menu_input.cpp
    tests/test_option_menu.cpp
    tests/test_graphics.cpp
    tests/test_key_bindings.cpp
    tests/test_save.cpp
    tests/test_sound_bank.cpp
    tests/test_mpeg2.cpp
    tests/test_net.cpp
    tests/test_physics.cpp
    tests/test_touch.cpp
)
target_link_libraries(txrd2r_tests PRIVATE txrd2r_core Threads::Threads)

enable_testing()
# CI has no disc, so ctest runs unit tests only; disc tests skip themselves without TXRD2R_DISC.
add_test(NAME unit COMMAND txrd2r_tests)
endif()

if(TXRD2R_BUILD_APP)
    if(NOT IOS) # one that is installed is the computer's
        find_package(SDL3 CONFIG QUIET)
    endif()
    if(NOT SDL3_FOUND)
        message(STATUS "SDL3 not found: fetching it from GitHub")
        include(FetchContent)
        set(SDL_SHARED OFF CACHE BOOL "" FORCE)
        set(SDL_STATIC ON CACHE BOOL "" FORCE)
        set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
        set(SDL_TESTS OFF CACHE BOOL "" FORCE)
        set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(SDL3
            GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
            GIT_TAG release-3.4.22
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(SDL3)
    endif()

    # Game: input, rendering, modes. Everything that needs SDL lives here, never in core.
    add_library(txrd2r_game STATIC
        src/audio/audio_out.cpp
        src/audio/car_sound_player.cpp
        src/audio/engine_player.cpp
        src/audio/note_player.cpp
        src/audio/system_sounds.cpp
        src/audio/music_player.cpp
        src/audio/sequencer.cpp
        src/game/boot.cpp
        src/game/car_run.cpp
        src/game/home_menu.cpp
        src/game/movie_player.cpp
        src/game/modes.cpp
        src/game/option_page.cpp
        src/game/system_data_page.cpp
        src/game/name_entry_page.cpp
    src/game/conquest_hub_page.cpp
    src/game/shop_page.cpp
    src/game/car_dealer_page.cpp
    src/game/car_view.cpp
    src/game/garage_page.cpp
    src/game/player_car_page.cpp
    src/game/parts.cpp
    src/game/car_setup.cpp
    src/game/course_cars.cpp
    src/game/driving_controls.cpp
    src/game/car_hearing.cpp
    src/game/race_music.cpp
    src/game/menu_music.cpp
    src/game/course_echo.cpp
    src/audio/echo.cpp
    src/game/car_sounds.cpp
    src/game/engine_sound.cpp
    src/game/race_car.cpp
    src/game/car_flames.cpp
    src/game/tyre_effects.cpp
    src/game/pad_shaking.cpp
    src/game/extras.cpp
    src/game/car_lamps.cpp
    src/game/race_camera.cpp
    src/game/race_sight.cpp
    src/game/pause_menu.cpp
    src/game/photo_camera.cpp
    src/game/photo_mode.cpp
    src/game/race_hud.cpp
    src/game/hud_sample.cpp
    src/game/corner_arrows.cpp
    src/game/course_guide.cpp
    src/game/race_results.cpp
    src/game/career.cpp
    src/game/new_day.cpp
    src/game/news_show.cpp
    src/game/lot_view.cpp
    src/game/prize_view.cpp
    src/game/parking.cpp
    src/game/progress.cpp
    src/game/save_edit.cpp
    src/game/save_editor.cpp
    src/game/connection_net.cpp
    src/game/connection_text.cpp
    src/game/race_calendar.cpp
    src/game/race_session.cpp
    src/game/race_records.cpp
    src/game/record_challenge.cpp
    src/game/versus_lobby.cpp
    src/game/versus_race.cpp
    src/game/versus_page.cpp
    src/game/race_rules.cpp
    src/game/rival_driver.cpp
    src/game/course_ground.cpp
    src/game/course_line.cpp
    src/game/course_walls.cpp
    src/game/wall_fit.cpp
    src/game/tuned_spec.cpp
    src/game/gearing.cpp
    src/game/car_record.cpp
    src/game/parts_shop.cpp
    src/game/car_panels.cpp
    src/game/tuned_car_dealer_page.cpp
    src/game/used_stock.cpp
    src/game/used_car_dealer_page.cpp
    src/game/parts_list.cpp
    src/game/parts_motion.cpp
    src/game/parts_page.cpp
    src/game/tune_up_page.cpp
    src/game/parts_library_page.cpp
    src/game/parts_shop_page.cpp
    src/game/number_plate_page.cpp
    src/game/settings_page.cpp
    src/game/course_picture.cpp
    src/game/course_map.cpp
    src/game/course_data_page.cpp
    src/game/go_pass_page.cpp
    src/game/parking_page.cpp
    src/game/sponsor_page.cpp
    src/game/mysterious_shop_page.cpp
    src/game/doll_page.cpp
    src/game/body_colour_page.cpp
    src/game/sponsor_stickers_page.cpp
    src/game/dress_up_page.cpp
    src/game/decals.cpp
    src/game/connection_page.cpp
    src/game/news_page.cpp
    src/game/player_stats_page.cpp
    src/game/prize_info_page.cpp
    src/game/sponsor_info_page.cpp
    src/game/boards_page.cpp
    src/game/car_figures.cpp
    src/game/record_challenge_page.cpp
    src/game/maker_strip.cpp
    src/game/record_lists.cpp
    src/game/record_car_page.cpp
    src/game/record_course_page.cpp
    src/game/record_exchange_page.cpp
    src/game/record_factory_page.cpp
    src/game/rival_info_page.cpp
    src/game/rival_list.cpp
    src/game/mail_page.cpp
    src/game/sponsors.cpp
    src/game/sponsor_team.cpp
    src/game/rival_challenge.cpp
    src/game/race_entry_page.cpp
    src/game/practice_page.cpp
    src/game/test_run_page.cpp
    src/game/rom_settings_page.cpp
        src/input/pad.cpp
        src/menu/dialog.cpp
        src/menu/help_bar.cpp
        src/menu/hud_header.cpp
        src/menu/screen_view.cpp
        src/menu/text_draw.cpp
        src/menu/touch_view.cpp
        src/render/renderer2d.cpp
        src/render/gpu_car.cpp
        src/render/gpu_shadow.cpp
        src/render/gpu_course.cpp
        src/render/gpu_photo.cpp
        src/render/gpu_prize.cpp
        src/render/gpu_tools.cpp
    )
    target_link_libraries(txrd2r_game PUBLIC txrd2r_core SDL3::SDL3)

    if(IOS)
        set(icon src/platform/ios/Assets.xcassets)
        if(TXRD2R_IOS_ICON) # the same catalog with the player's picture in it, made in the build folder
            file(COPY ${icon} DESTINATION ${CMAKE_CURRENT_BINARY_DIR}/own-icon)
            set(icon ${CMAKE_CURRENT_BINARY_DIR}/own-icon/Assets.xcassets)
            configure_file(${TXRD2R_IOS_ICON} ${icon}/AppIcon.appiconset/icon.png COPYONLY)
        endif()
        add_executable(txrd2r MACOSX_BUNDLE src/app/main.cpp src/app/player_disc.cpp src/platform/ios/phone.mm ${icon})
        set_source_files_properties(${icon} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        set_source_files_properties(src/platform/ios/phone.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
        target_link_libraries(txrd2r PRIVATE txrd2r_game "-framework UIKit" "-framework Foundation" "-framework UniformTypeIdentifiers" "-framework Photos")
        set_target_properties(txrd2r PROPERTIES
            MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/ios/Info.plist.in
            XCODE_GENERATE_SCHEME ON
            XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${TXRD2R_IOS_BUNDLE_ID}"
            XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${TXRD2R_IOS_TEAM}"
            XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic
            XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY 1
            XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon)
        return()
    endif()

    add_executable(txrd2r src/app/main.cpp src/app/player_disc.cpp)
    target_link_libraries(txrd2r PRIVATE txrd2r_game)

    if(APPLE) # only when asked for
        set(icon ${CMAKE_CURRENT_BINARY_DIR}/mac-icon/AppIcon.icns)
        file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/mac-icon)
        add_custom_command(OUTPUT ${icon}
            COMMAND xcrun swift ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_mac_icon.swift ${TXRD2R_MAC_ICON} ${icon}
            DEPENDS tools/make_mac_icon.swift ${TXRD2R_MAC_ICON} VERBATIM)
        add_executable(txrd2r_app EXCLUDE_FROM_ALL MACOSX_BUNDLE src/app/main.cpp src/app/player_disc.cpp ${icon})
        set_source_files_properties(${icon} PROPERTIES GENERATED ON MACOSX_PACKAGE_LOCATION Resources)
        target_link_libraries(txrd2r_app PRIVATE txrd2r_game)
        set_target_properties(txrd2r_app PROPERTIES OUTPUT_NAME "TXR Drift 2"
            MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/mac/Info.plist.in)
        add_custom_command(TARGET txrd2r_app POST_BUILD
            COMMAND codesign --force --sign ${TXRD2R_MAC_SIGN} $<TARGET_BUNDLE_DIR:txrd2r_app> VERBATIM)
    endif()

    add_executable(txrd2r_game_tests tests/test_main.cpp tests/test_boot.cpp tests/test_screen_view.cpp tests/test_parts.cpp
        tests/test_gearing.cpp tests/test_car_setup.cpp tests/test_car_record.cpp tests/test_parts_shop.cpp tests/test_used_stock.cpp
        tests/test_course_data.cpp
        tests/test_metric.cpp tests/test_sponsors.cpp tests/test_decals.cpp tests/test_weather_dolls.cpp tests/test_save_edit.cpp tests/test_connection_net.cpp tests/test_news_show.cpp tests/test_rival_list.cpp tests/test_sponsor_team.cpp
        tests/test_car_contact.cpp tests/test_car_hearing.cpp tests/test_car_sounds.cpp tests/test_course.cpp tests/test_course_ground.cpp tests/test_course_line.cpp tests/test_course_walls.cpp tests/test_driving_controls.cpp tests/test_engine_sound.cpp tests/test_new_day.cpp tests/test_parking.cpp tests/test_race_calendar.cpp tests/test_race_camera.cpp tests/test_race_sight.cpp tests/test_race_hud.cpp tests/test_corner_arrows.cpp tests/test_course_guide.cpp tests/test_parts_motion.cpp tests/test_race_results.cpp tests/test_race_lamps.cpp tests/test_pad_shaking.cpp tests/test_car_flames.cpp tests/test_tyre_effects.cpp tests/test_race_music.cpp tests/test_menu_music.cpp tests/test_sequence.cpp tests/test_echo.cpp tests/test_race_rules.cpp tests/test_race_rewards.cpp tests/test_rival_driver.cpp tests/test_pad.cpp tests/test_photo.cpp tests/test_versus.cpp tests/test_versus_room.cpp tests/test_record_challenge.cpp)
    target_link_libraries(txrd2r_game_tests PRIVATE txrd2r_game)
    add_test(NAME game COMMAND txrd2r_game_tests)
endif()
