juce_add_console_app(Agean_EngineTest PRODUCT_NAME "Agean_EngineTest")
target_sources(Agean_EngineTest PRIVATE EngineTest.cpp ../Source/DSP/Engine.cpp)
target_include_directories(Agean_EngineTest PRIVATE ../Source)
target_compile_definitions(Agean_EngineTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(Agean_EngineTest PRIVATE juce::juce_dsp juce::juce_recommended_config_flags)

juce_add_console_app(Agean_Snapshot PRODUCT_NAME "Agean_Snapshot")
target_sources(Agean_Snapshot PRIVATE Snapshot.cpp
    ../Source/DSP/Engine.cpp ../Source/GUI/Painting.cpp ../Source/GUI/PedalParts.cpp
    ../Source/PluginProcessor.cpp ../Source/PluginEditor.cpp)
target_include_directories(Agean_Snapshot PRIVATE ../Source)
target_compile_definitions(Agean_Snapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(Agean_Snapshot PRIVATE AgeanBreezeFonts juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
