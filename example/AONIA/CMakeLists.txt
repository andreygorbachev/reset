project("${PROJECT_NAME}_AONIA" LANGUAGES CXX)

configure_file(data/f1-data.csv f1-data.csv COPYONLY)
configure_file(data/sofia-beta-version.csv sofia-beta-version.csv COPYONLY)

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
  data/f1-data.csv
  data/sofia-beta-version.csv
)
