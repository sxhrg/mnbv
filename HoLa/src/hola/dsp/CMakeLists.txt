add_library(hola_dsp STATIC
    audio_buffer.h audio_buffer.cpp
    filter.h filter.cpp
    dynamics.h dynamics.cpp
    spectrum.h spectrum.cpp
    waveform_bridge.h waveform_bridge.cpp
    resample.h resample.cpp
    timestretch.h timestretch.cpp
    effects.h effects.cpp
    parametric_eq.h parametric_eq.cpp
    wav_io.h wav_io.cpp
    mixer.h mixer.cpp
)
target_include_directories(hola_dsp PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hola_dsp PUBLIC hola_core hola_algo)
target_compile_features(hola_dsp PUBLIC cxx_std_20)

if(HOLA_BUILD_TESTS)
    add_executable(hola_dsp_waveform_bridge_smoke
        waveform_bridge_smoke.cpp
    )
    add_executable(hola_dsp_spectrum_smoke
        spectrum_smoke.cpp
    )
    add_executable(hola_dsp_timestretch_smoke
        timestretch_smoke.cpp
    )

    target_include_directories(hola_dsp_waveform_bridge_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )
    target_include_directories(hola_dsp_spectrum_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )
    target_include_directories(hola_dsp_timestretch_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_link_libraries(hola_dsp_waveform_bridge_smoke PRIVATE
        hola_dsp
    )
    target_link_libraries(hola_dsp_spectrum_smoke PRIVATE
        hola_dsp
    )
    target_link_libraries(hola_dsp_timestretch_smoke PRIVATE
        hola_dsp
    )

    add_test(NAME hola_dsp_waveform_bridge_smoke COMMAND hola_dsp_waveform_bridge_smoke)
    add_test(NAME hola_dsp_spectrum_smoke COMMAND hola_dsp_spectrum_smoke)
    add_test(NAME hola_dsp_timestretch_smoke COMMAND hola_dsp_timestretch_smoke)
endif()
