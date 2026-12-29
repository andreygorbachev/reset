project("${PROJECT_NAME}_Nowa" LANGUAGES CXX)

configure_file("data/SHORT_RATES.csv" "SHORT_RATES.csv" COPYONLY)
configure_file("data/SHORT_RATES (1).csv" "SHORT_RATES (1).csv" COPYONLY)
configure_file("data/SHORT_RATES (2).csv" "SHORT_RATES (2).csv" COPYONLY)

add_executable(${PROJECT_NAME}
  example.cpp
)

target_link_libraries(${PROJECT_NAME} PRIVATE
  reset_example_util
  reset
  fin-calendar_static-data
)

# to make IDE to show this file as part of the project
target_sources(${PROJECT_NAME} PRIVATE
  "Nowa_average.h"
  "data/SHORT_RATES.csv"
  "data/SHORT_RATES (1).csv"
  "data/SHORT_RATES (2).csv"
)
