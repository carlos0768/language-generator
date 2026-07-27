add_library(lang_engine STATIC
  src/Phonemes.cpp
  src/RuleApply.cpp
  src/RuleLibrary.cpp
  src/GrammarCoupling.cpp
  src/EvolutionEngine.cpp
  src/SimulationResult.cpp
  src/Serialization.cpp
  src/ProtoX.cpp
  src/SampleLanguages.cpp
  src/Translation.cpp
  src/CoreVocabulary.cpp
  src/JapaneseMorphology.cpp
)

target_include_directories(lang_engine
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party
)

target_compile_features(lang_engine PUBLIC cxx_std_20)

find_package(Threads REQUIRED)
target_link_libraries(lang_engine PUBLIC Threads::Threads)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(lang_engine PRIVATE -Wall -Wextra)
endif()
