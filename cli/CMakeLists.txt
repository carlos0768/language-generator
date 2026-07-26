add_executable(langevolve main.cpp)
target_link_libraries(langevolve PRIVATE lang_engine)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(langevolve PRIVATE -Wall -Wextra)
endif()
