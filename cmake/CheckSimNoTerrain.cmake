if(NOT SIM_DIR)
    message(FATAL_ERROR "SIM_DIR is required")
endif()

file(GLOB_RECURSE sim_files
     "${SIM_DIR}/*.h"
     "${SIM_DIR}/*.hpp"
     "${SIM_DIR}/*.cpp"
     "${SIM_DIR}/*.cc")

foreach(path IN LISTS sim_files)
    file(READ "${path}" text)
    if(text MATCHES "Terrain\\.h" OR text MATCHES "TerrainData\\.h" OR text MATCHES "Fx/Terrain")
        message(FATAL_ERROR "${path} includes terrain headers")
    endif()
endforeach()
