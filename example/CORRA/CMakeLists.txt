project("${PROJECT_NAME}_CORRA" LANGUAGES CXX)

configure_file(data/CORRA.csv CORRA.csv COPYONLY)
configure_file(data/CORRA_Compounded_Index.csv CORRA_Compounded_Index.csv COPYONLY)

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
  data/CORRA.csv
  data/CORRA_Compounded_Index.csv
)
