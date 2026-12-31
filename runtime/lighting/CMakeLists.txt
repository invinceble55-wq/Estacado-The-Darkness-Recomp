add_library(EstacadoLighting STATIC
    archive.cpp materials.cpp world.cpp bvh.cpp stream.cpp)
target_compile_features(EstacadoLighting PRIVATE cxx_std_20)
target_compile_options(EstacadoLighting PRIVATE /EHsc)
target_include_directories(EstacadoLighting SYSTEM PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../../external/ReXGlue/thirdparty")
