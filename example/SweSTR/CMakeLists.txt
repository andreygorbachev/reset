project("${PROJECT_NAME}_SweSTR" LANGUAGES CXX)

configure_file("data/SWESTR_2026-12-24_16_1.csv" "SWESTR_2026-12-24_16_1.csv" COPYONLY)
configure_file("data/SWESTR_2026-12-24_16_2.csv" "SWESTR_2026-12-24_16_2.csv" COPYONLY)
configure_file("data/dataserie---historiska-skattningar-av-swestr.csv" "dataserie---historiska-skattningar-av-swestr.csv" COPYONLY)

add_executable(${PROJECT_NAME}
  example.cpp
)

target_link_libraries(${PROJECT_NAME} PRIVATE
  reset_example_util
  reset
  calendar_static-data
  fin-calendar_static-data
)

# to make IDE to show this file as part of the project
target_sources(${PROJECT_NAME} PRIVATE
  "data/SWESTR_2026-12-24_16_1.csv"
  "data/SWESTR_2026-12-24_16_2.csv"
  "data/dataserie---historiska-skattningar-av-swestr.csv"
)
