cmake_minimum_required(VERSION 3.22)
project(Verge VERSION 0.4.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
add_subdirectory("${JUCE_DIR}" juce)

set(verge_generate_manifest FALSE)
if(APPLE)
    set(verge_generate_manifest TRUE)
endif()

juce_add_plugin(Verge COMPANY_NAME "other ear" BUNDLE_ID audio.otherear.verge
    PLUGIN_MANUFACTURER_CODE Othr PLUGIN_CODE Vrg1 FORMATS VST3 PRODUCT_NAME "VERGE"
    COPY_PLUGIN_AFTER_BUILD FALSE VST3_AUTO_MANIFEST ${verge_generate_manifest}
    VST3_CATEGORIES Fx Spatial)
target_sources(Verge PRIVATE Verge.cpp)
target_compile_definitions(Verge PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Verge PRIVATE juce::juce_audio_processors)



if(WIN32)
    set_property(TARGET Verge_rc_lib PROPERTY SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/Verge.rc")
    target_include_directories(Verge_rc_lib PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
else()
    juce_add_binary_data(VergeAssets
        HEADER_NAME VergeAssets.h NAMESPACE VergeAssets
        SOURCES skin.png fonts/BarlowSemiCondensed-Regular.ttf fonts/BarlowSemiCondensed-Bold.ttf)
    set_property(TARGET VergeAssets PROPERTY POSITION_INDEPENDENT_CODE ON)
    target_compile_definitions(Verge PRIVATE VERGE_EMBEDDED_ASSETS=1)
    target_link_libraries(Verge PRIVATE VergeAssets)
endif()

