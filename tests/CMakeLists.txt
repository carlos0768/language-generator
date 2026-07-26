add_executable(lang_tests
  test_main.cpp
  test_features.cpp
  test_rules.cpp
  test_diffusion.cpp
  test_determinism.cpp
  test_grammar.cpp
  test_serialization.cpp
  test_queries.cpp
  test_samples.cpp
  test_translation.cpp
)

target_link_libraries(lang_tests PRIVATE lang_engine)
target_include_directories(lang_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)

add_test(NAME unit_tests COMMAND lang_tests)

if(LANGSIM_BUILD_CLI)
  # End-to-end: the demo must run, and a saved project must re-verify.
  add_test(NAME cli_demo COMMAND langevolve demo --generations 200)
  add_test(
    NAME cli_determinism
    COMMAND
      ${CMAKE_COMMAND}
      -DLANGEVOLVE=$<TARGET_FILE:langevolve>
      -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cli_determinism.cmake)
endif()
