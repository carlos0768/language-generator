# E2E gate: simulate -> save -> reload -> resimulate must be identical.
set(project "${WORK_DIR}/cli_determinism_project.json")

execute_process(
  COMMAND ${LANGEVOLVE} simulate --out ${project} --generations 300 --seed 12345
  RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "simulate failed (${rc})")
endif()

execute_process(
  COMMAND ${LANGEVOLVE} verify ${project} --determinism
  RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "determinism verification failed (${rc})")
endif()
