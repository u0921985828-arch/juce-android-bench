# ============================================================================
#  Zati — native sampler (JUCE / C++)  ·  by ARTiFACTS
#  Desktop-first standalone app. Android export is done later by the user in
#  Android Studio (see README). JUCE is fetched & pinned via FetchContent; no
#  Projucer, no vendored JUCE checkout.
# ============================================================================
cmake_minimum_required(VERSION 3.22)

#  La version la manda Zati.jucer, que es lo que compila la APK: aqui se
#  repite y el dia que una cambie sin la otra el escritorio y el telefono dicen
#  cosas distintas.
project(Zati VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

#  estabilidad#33: build con sanitizador, -DZATI_SANITIZE=address|undefined|thread.
set(ZATI_SANITIZE "" CACHE STRING "Sanitizador para la app y los bancos (address, undefined, thread)")
if(ZATI_SANITIZE)
    add_compile_options(-fsanitize=${ZATI_SANITIZE} -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=${ZATI_SANITIZE})
    set(ZATI_LTO OFF CACHE BOOL "" FORCE)
    message(STATUS "Zati: sanitizador ${ZATI_SANITIZE}, sin LTO")
endif()

# --- Fetch JUCE (PINNED tag — never track master/develop) -------------------
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15         # pinned; bump deliberately, not automatically
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# --- Standalone GUI app -----------------------------------------------------
juce_add_gui_app(Zati
    PRODUCT_NAME "Zati"
    COMPANY_NAME "ARTiFACTS"
    BUNDLE_ID    "com.artifacts.zati"
)

juce_generate_juce_header(Zati)

# La letra de la casa (Oswald, dos pesos), las texturas y los 64 sonidos
# de fabrica (Source/kit, Ogg Vorbis): grabaciones CC0 y sintesis propia,
# con la procedencia de cada uno en Tools/fabrica/PROCEDENCIA.md.
juce_add_binary_data(ZatiData SOURCES
    Source/fonts/OswaldBold.ttf
    Source/fonts/OswaldMedium.ttf
    Source/texturas/papel.png
    Source/texturas/grafito.png
    Source/texturas/acero.png
    Source/texturas/laca.png
    Source/kit/kit_00_kick.ogg
    Source/kit/kit_01_snare.ogg
    Source/kit/kit_02_hat.ogg
    Source/kit/kit_03_open.ogg
    Source/kit/kit_04_rim.ogg
    Source/kit/kit_05_tom_lo.ogg
    Source/kit/kit_06_tom_mi.ogg
    Source/kit/kit_07_tom_hi.ogg
    Source/kit/kit_08_clap.ogg
    Source/kit/kit_09_ride.ogg
    Source/kit/kit_10_crash.ogg
    Source/kit/kit_11_shake.ogg
    Source/kit/kit_12_conga.ogg
    Source/kit/kit_13_cowbell.ogg
    Source/kit/kit_14_tamb.ogg
    Source/kit/kit_15_splash.ogg
    Source/kit/kit_16_bd.ogg
    Source/kit/kit_17_sd.ogg
    Source/kit/kit_18_ch.ogg
    Source/kit/kit_19_oh.ogg
    Source/kit/kit_20_rs.ogg
    Source/kit/kit_21_lt.ogg
    Source/kit/kit_22_mt.ogg
    Source/kit/kit_23_ht.ogg
    Source/kit/kit_24_cp.ogg
    Source/kit/kit_25_cy.ogg
    Source/kit/kit_26_cb.ogg
    Source/kit/kit_27_clave.ogg
    Source/kit/kit_28_maraca.ogg
    Source/kit/kit_29_lc.ogg
    Source/kit/kit_30_mc.ogg
    Source/kit/kit_31_hc.ogg
    Source/kit/kit_32_vinyl.ogg
    Source/kit/kit_33_hiss.ogg
    Source/kit/kit_34_riser.ogg
    Source/kit/kit_35_fall.ogg
    Source/kit/kit_36_impact.ogg
    Source/kit/kit_37_click.ogg
    Source/kit/kit_38_static.ogg
    Source/kit/kit_39_wind.ogg
    Source/kit/kit_40_thump.ogg
    Source/kit/kit_41_glitch.ogg
    Source/kit/kit_42_scrape.ogg
    Source/kit/kit_43_boom.ogg
    Source/kit/kit_44_tick.ogg
    Source/kit/kit_45_swell.ogg
    Source/kit/kit_46_crackl.ogg
    Source/kit/kit_47_drone.ogg
    Source/kit/kit_48_bass.ogg
    Source/kit/kit_49_saw_bs.ogg
    Source/kit/kit_50_sub_bs.ogg
    Source/kit/kit_51_stab.ogg
    Source/kit/kit_52_chord.ogg
    Source/kit/kit_53_minor.ogg
    Source/kit/kit_54_pad.ogg
    Source/kit/kit_55_bell.ogg
    Source/kit/kit_56_pluck.ogg
    Source/kit/kit_57_key.ogg
    Source/kit/kit_58_organ.ogg
    Source/kit/kit_59_brass.ogg
    Source/kit/kit_60_string.ogg
    Source/kit/kit_61_fifth.ogg
    Source/kit/kit_62_lead.ogg
    Source/kit/kit_63_arp.ogg
    Source/kit/kit_64_kick.ogg
    Source/kit/kit_65_snare.ogg
    Source/kit/kit_66_hat.ogg
    Source/kit/kit_67_open.ogg
    Source/kit/kit_68_snap.ogg
    Source/kit/kit_69_long_bd.ogg
    Source/kit/kit_70_snare_2.ogg
    Source/kit/kit_71_bell_prc.ogg
    Source/kit/kit_72_clap.ogg
    Source/kit/kit_73_crash.ogg
    Source/kit/kit_74_shaker.ogg
    Source/kit/kit_75_tom.ogg
    Source/kit/kit_76_glide_bs.ogg
    Source/kit/kit_77_dark_key.ogg
    Source/kit/kit_78_flute.ogg
    Source/kit/kit_79_choir.ogg
    Source/kit/kit_80_kick.ogg
    Source/kit/kit_81_snare.ogg
    Source/kit/kit_82_hat.ogg
    Source/kit/kit_83_open.ogg
    Source/kit/kit_84_rim.ogg
    Source/kit/kit_85_deep_bd.ogg
    Source/kit/kit_86_rim_clap.ogg
    Source/kit/kit_87_conga.ogg
    Source/kit/kit_88_clap.ogg
    Source/kit/kit_89_ride.ogg
    Source/kit/kit_90_shaker.ogg
    Source/kit/kit_91_tamb.ogg
    Source/kit/kit_92_organ_bs.ogg
    Source/kit/kit_93_piano_ch.ogg
    Source/kit/kit_94_stab.ogg
    Source/kit/kit_95_vox.ogg
    Source/kit/kit_96_kick.ogg
    Source/kit/kit_97_snare.ogg
    Source/kit/kit_98_hat.ogg
    Source/kit/kit_99_open.ogg
    Source/kit/kit_100_rim.ogg
    Source/kit/kit_101_rumble.ogg
    Source/kit/kit_102_noise_sd.ogg
    Source/kit/kit_103_low_tom.ogg
    Source/kit/kit_104_clap.ogg
    Source/kit/kit_105_ride.ogg
    Source/kit/kit_106_shaker.ogg
    Source/kit/kit_107_metal.ogg
    Source/kit/kit_108_acid.ogg
    Source/kit/kit_109_dub_ch.ogg
    Source/kit/kit_110_rave.ogg
    Source/kit/kit_111_sweep.ogg
    Source/kit/kit_112_kick.ogg
    Source/kit/kit_113_snare.ogg
    Source/kit/kit_114_hat.ogg
    Source/kit/kit_115_open.ogg
    Source/kit/kit_116_rim.ogg
    Source/kit/kit_117_soft_bd.ogg
    Source/kit/kit_118_brush.ogg
    Source/kit/kit_119_wood.ogg
    Source/kit/kit_120_snaps.ogg
    Source/kit/kit_121_ride.ogg
    Source/kit/kit_122_shaker.ogg
    Source/kit/kit_123_vinyl.ogg
    Source/kit/kit_124_up_bass.ogg
    Source/kit/kit_125_ep_chord.ogg
    Source/kit/kit_126_nylon.ogg
    Source/kit/kit_127_kalimba.ogg
    Source/kit/kit_128_kick.ogg
    Source/kit/kit_129_snare.ogg
    Source/kit/kit_130_hat.ogg
    Source/kit/kit_131_open.ogg
    Source/kit/kit_132_rim.ogg
    Source/kit/kit_133_dust_bd.ogg
    Source/kit/kit_134_crack_sd.ogg
    Source/kit/kit_135_bongo.ogg
    Source/kit/kit_136_clap.ogg
    Source/kit/kit_137_crash.ogg
    Source/kit/kit_138_tamb.ogg
    Source/kit/kit_139_scratch.ogg
    Source/kit/kit_140_fat_bass.ogg
    Source/kit/kit_141_piano.ogg
    Source/kit/kit_142_horns.ogg
    Source/kit/kit_143_strings.ogg
    Source/kit/kit_144_kick.ogg
    Source/kit/kit_145_snare.ogg
    Source/kit/kit_146_hat.ogg
    Source/kit/kit_147_open.ogg
    Source/kit/kit_148_ghost.ogg
    Source/kit/kit_149_sub_bd.ogg
    Source/kit/kit_150_room_sd.ogg
    Source/kit/kit_151_hi_tom.ogg
    Source/kit/kit_152_clap.ogg
    Source/kit/kit_153_ride.ogg
    Source/kit/kit_154_shaker.ogg
    Source/kit/kit_155_glitch.ogg
    Source/kit/kit_156_reese.ogg
    Source/kit/kit_157_air_pad.ogg
    Source/kit/kit_158_stab.ogg
    Source/kit/kit_159_rise.ogg
    Source/kit/kit_160_kick.ogg
    Source/kit/kit_161_snare.ogg
    Source/kit/kit_162_hat.ogg
    Source/kit/kit_163_open.ogg
    Source/kit/kit_164_rim.ogg
    Source/kit/kit_165_low_bd.ogg
    Source/kit/kit_166_timbal.ogg
    Source/kit/kit_167_tumba.ogg
    Source/kit/kit_168_clap.ogg
    Source/kit/kit_169_crash.ogg
    Source/kit/kit_170_guira.ogg
    Source/kit/kit_171_bongo.ogg
    Source/kit/kit_172_bass.ogg
    Source/kit/kit_173_pluck.ogg
    Source/kit/kit_174_marimba.ogg
    Source/kit/kit_175_siren.ogg
    Source/kit/kit_176_cajon.ogg
    Source/kit/kit_177_cajon_sd.ogg
    Source/kit/kit_178_maraca.ogg
    Source/kit/kit_179_egg.ogg
    Source/kit/kit_180_claves.ogg
    Source/kit/kit_181_dum.ogg
    Source/kit/kit_182_tak.ogg
    Source/kit/kit_183_pa.ogg
    Source/kit/kit_184_palmas.ogg
    Source/kit/kit_185_gong.ogg
    Source/kit/kit_186_egg_soft.ogg
    Source/kit/kit_187_castanet.ogg
    Source/kit/kit_188_tumba.ogg
    Source/kit/kit_189_conga.ogg
    Source/kit/kit_190_bongo_hi.ogg
    Source/kit/kit_191_bongo_lo.ogg
    Source/inst/ins_bsin.ogg
    Source/inst/ins_late.ogg
    Source/inst/ins_bfme.ogg
    Source/inst/ins_lami.ogg
    Source/inst/ins_leng.ogg
    Source/inst/ins_fmel.ogg
    Source/inst/ins_fmbr.ogg
    Source/inst/ins_draw.ogg
    Source/inst/ins_perc.ogg
    Source/inst/ins_rock.ogg
    Source/inst/ins_tubo.ogg
    Source/inst/ins_orqu.ogg
    Source/inst/ins_viol.ogg
    Source/inst/ins_vila.ogg
    Source/inst/ins_chel.ogg
    Source/inst/ins_sint.ogg
    Source/inst/ins_barr.ogg
    Source/inst/ins_frot.ogg
    Source/inst/ins_cine.ogg
    Source/inst/ins_corp.ogg
    Source/inst/ins_nuev.ogg
    Source/inst/ins_tubu.ogg
    Source/inst/ins_gloc.ogg
    Source/inst/ins_hang.ogg
    Source/inst/ins_cris.ogg
    Source/inst/ins_vaso.ogg
    Source/inst/ins_vibr.ogg
    Source/inst/ins_secc.ogg
    Source/inst/ins_trom.ogg
    Source/inst/ins_hoor.ogg
    Source/inst/ins_mets.ogg
    Source/inst/ins_tbon.ogg
    Source/inst/ins_voca.ogg
    Source/inst/ins_vocu.ogg
    Source/inst/ins_voce.ogg
    Source/inst/ins_nylo.ogg
    Source/inst/ins_acer.ogg
    Source/inst/ins_elec.ogg
    Source/inst/ins_bajo.ogg
    Source/inst/ins_ukel.ogg
    Source/inst/ins_puab.ogg
    Source/inst/ins_mari.ogg
    Source/inst/ins_xilo.ogg
    Source/inst/ins_kali.ogg
    Source/inst/ins_khim.ogg
    Source/inst/ins_clav.ogg
    Source/inst/ins_clvc.ogg
    Source/inst/ins_flau.ogg
    Source/inst/ins_cali.ogg
    Source/inst/ins_reco.ogg
    Source/inst/ins_ocar.ogg
    Source/inst/ins_beix.ogg
    Source/inst/ins_clar.ogg
    Source/inst/ins_oboe.ogg
    Source/inst/ins_arpa.ogg
    Source/inst/ins_koto.ogg
    Source/inst/ins_cita.ogg
    Source/inst/ins_pizz.ogg
    Source/inst/ins_gran.ogg
    Source/inst/ins_vert.ogg
    Source/inst/ins_honk.ogg
    Source/inst/ins_acor.ogg
    Source/inst/ins_arin.ogg
    Source/inst/ins_band.ogg
    Source/inst/ins_sita.ogg
    Source/inst/ins_tamp.ogg
    Source/inst/ins_cont.ogg
    Source/inst/ins_fago.ogg
    Source/inst/ins_saxo.ogg
    Source/inst/ins_gait.ogg
)

target_sources(Zati PRIVATE
    Source/Main.cpp
    Source/MainComponent.cpp
    Source/MainComponent_Layout.cpp
    Source/MainComponent_Paint.cpp
    Source/MainComponent_Audit.cpp
    Source/AudioEngine.cpp
    Source/SampleLoader.cpp
    Source/AudioFocus.cpp
    Source/Lang.cpp
    Source/SystemInsets.cpp
    Source/Sistema.cpp
    Source/DeviceTier.cpp
    Source/SessionKeeper.cpp
    Source/AppStorage.cpp
    Source/SalidaPrevia.cpp
    Source/MediaStore.cpp
    Source/Sintes.cpp
    Source/Grabados.cpp
)

# --- Compile definitions ----------------------------------------------------
#  GPLv3 / trial mode: splash screen + usage reporting stay ON. Swap to a
#  commercial config (splash off) only after a JUCE licence is purchased.
target_compile_definitions(Zati PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_DISPLAY_SPLASH_SCREEN=1
    JUCE_REPORT_APP_USAGE=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1          # decode MP3 (common on phones)
    JUCE_STRICT_REFCOUNTEDPOINTER=1   # catches ref-count misuse at compile time
)

# --- Modules ----------------------------------------------------------------
#  juce_audio_utils transitively pulls audio_basics/devices/formats/processors,
#  gui_basics, events, core, data_structures, graphics — and AudioAppComponent.
target_link_libraries(Zati PRIVATE
    ZatiData
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)

#  --- EL ENLACE, QUE ERA CUARENTA MINUTOS POR BINARIO ------------------------
#
#  `juce_recommended_lto_flags` pone `-flto` a secas, y GCC lo resuelve con
#  «using serial compilation of 121 LTRANS jobs»: ciento veintiun trabajos EN
#  SERIE, un solo hilo, con las otras tres CPU paradas. Medido: cuarenta minutos
#  de enlace contra dos de compilacion, y el banco se corre varias veces por
#  tanda, asi que el coste no es el enlace sino las iteraciones que no se hacen.
#
#  Se reparte entre los nucleos en vez de quitarlo: la optimizacion es la misma,
#  lo que cambia es que la haga uno o la hagan todos. El APK que sale del CI la
#  lleva igual, que es lo que importaba conservar.
#
#  Solo GCC y Clang; en el resto se deja `-flto` tal cual, que es lo que habia.
#
#  Y SE PUEDE APAGAR PARA ITERAR: con LTO cada arreglo de una linea vuelve a
#  optimizar el programa entero al enlazar, JUCE incluido. Un arbol de trabajo
#  sin LTO (-DZATI_LTO=OFF) se mide con los mismos bancos; los que cronometran
#  y la APK siguen saliendo de uno con LTO.
option(ZATI_LTO "Enlazar con LTO (apagar solo para iterar)" ON)
if(NOT ZATI_LTO)
    message(STATUS "Zati: sin LTO (arbol de trabajo)")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    include(ProcessorCount)
    ProcessorCount(ZATI_NPROC)
    if(ZATI_NPROC EQUAL 0)
        set(ZATI_NPROC 1)
    endif()
    target_compile_options(Zati PRIVATE -flto=${ZATI_NPROC})
    target_link_options   (Zati PRIVATE -flto=${ZATI_NPROC})
else()
    target_link_libraries(Zati PRIVATE juce::juce_recommended_lto_flags)
endif()

# ---------------------------------------------------------------------------
#  The bench.
#
#  Two halves, and neither is a unit test: they are the app under the load a
#  stand puts on it. The interface half needs no target at all — the app
#  measures itself when ZATI_AUDIT is set (see Source/UiAudit.h). This is the
#  audio half: the engine driven the way a demo drives it, with the output
#  checked for the three things that end one — silence, a NaN, and a block
#  that took longer than it had.
#
#      cmake -B build -DZATI_BENCH=ON && cmake --build build --target StressTest
#      ./build/StressTest_artefacts/StressTest
# ---------------------------------------------------------------------------
option(ZATI_BENCH "Build the engine stress bench" OFF)

if(ZATI_BENCH)
    juce_add_console_app(StressTest PRODUCT_NAME "StressTest")
    juce_generate_juce_header(StressTest)
    #  monitor#: y `AudioFocus.cpp`, por `RutaAudio::esEscuchaPersonal`. Es la
    #  guarda del monitor directo -lo unico que impide que el microfono salga
    #  por un altavoz y vuelva-, y una guarda que el banco no puede mirar es una
    #  guarda que un dia deja de guardar.
    target_sources(StressTest PRIVATE Tests/StressTest.cpp Source/AudioEngine.cpp Source/Sintes.cpp Source/Grabados.cpp
                                      Source/AudioFocus.cpp)
    target_compile_definitions(StressTest PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STRICT_REFCOUNTEDPOINTER=1)
    target_link_libraries(StressTest PRIVATE
        #  LOS SONIDOS DE FABRICA YA NO SALEN TODOS DE UNA FORMULA, asi que el
        #  banco del motor necesita los mismos bytes que la app. Desde que la
        #  mitad de la fabrica son grabaciones, Kits.h llama a
        #  BinaryData::getNamedResource y este objetivo no enlazaba ZatiData:
        #  no es que midiera de menos, es que no COMPILABA -"'BinaryData' has
        #  not been declared"- y nadie se entero porque la tanda anterior se
        #  midio antes de meter los FLAC.
        ZatiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    #  Lo que entra del disco: ficheros hostiles por los dos lectores. Ver Tests/muestras.py.
    juce_add_console_app(Carga PRODUCT_NAME "Carga")
    juce_generate_juce_header(Carga)
    target_sources(Carga PRIVATE Tests/Carga.cpp Source/AudioEngine.cpp Source/Sintes.cpp Source/Grabados.cpp
        Source/SampleLoader.cpp Source/DeviceTier.cpp Source/Lang.cpp Source/AppStorage.cpp)
    target_compile_definitions(Carga PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STRICT_REFCOUNTEDPOINTER=1
        JUCE_USE_MP3AUDIOFORMAT=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(Carga PRIVATE ZatiData juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

    #  Y el de MUCHA GENTE, que es otra cosa que el de mucha carga: un millon
    #  de sesiones distintas, cada una con su semilla, su aparato y su tirada
    #  de acciones. Ver Tests/Soak.cpp.
    juce_add_console_app(Soak PRODUCT_NAME "Soak")
    juce_generate_juce_header(Soak)
    target_sources(Soak PRIVATE Tests/Soak.cpp Source/AudioEngine.cpp Source/Sintes.cpp Source/Grabados.cpp)
    target_compile_definitions(Soak PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STRICT_REFCOUNTEDPOINTER=1)
    target_link_libraries(Soak PRIVATE
        #  Y AQUI TAMBIEN, por lo mismo y con el mismo sintoma: el arreglo de
        #  ZatiData se hizo en StressTest -que era el que se corria esa tanda- y
        #  Soak y Cpu se quedaron sin el. "'BinaryData' has not been declared":
        #  no median de menos, es que no compilaban. Un banco que no compila no
        #  falla, no esta - y este es el que mide un millon de sesiones.
        ZatiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    #  Y el de CUANTO CUESTA CADA COSA. Ver Tests/Cpu.cpp: una fila por etapa
    #  aislada contra el mismo silencio, porque "optimizar la CPU" sin la
    #  tabla es elegir a ojo cual de veinte bucles es el caro.
    juce_add_console_app(Cpu PRODUCT_NAME "Cpu")
    juce_generate_juce_header(Cpu)
    target_sources(Cpu PRIVATE Tests/Cpu.cpp Source/AudioEngine.cpp Source/Sintes.cpp Source/Grabados.cpp)
    target_compile_definitions(Cpu PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STRICT_REFCOUNTEDPOINTER=1)
    target_link_libraries(Cpu PRIVATE
        ZatiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    #  Y el de COMO SUENA CADA EFECTO, las mismas cinco preguntas para los treinta. Ver Tests/Efectos.cpp.
    juce_add_console_app(Efectos PRODUCT_NAME "Efectos")
    juce_generate_juce_header(Efectos)
    target_sources(Efectos PRIVATE Tests/Efectos.cpp Source/AudioEngine.cpp Source/Sintes.cpp Source/Grabados.cpp)
    target_compile_definitions(Efectos PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STRICT_REFCOUNTEDPOINTER=1)
    target_link_libraries(Efectos PRIVATE
        ZatiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()
