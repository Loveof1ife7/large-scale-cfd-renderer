# Initial cache for a fresh Voreen build directory.
set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type")
set(VRN_BUILD_VOREENVE OFF CACHE BOOL "Build Voreen's visual editor")
set(VRN_BUILD_VOREENTOOL ON CACHE BOOL "Build the batch rendering entry")
set(VRN_BUILD_LIB_VOREENCORE ON CACHE BOOL "Build the Voreen core library")
set(VRN_BUILD_LIB_VOREENQT ON CACHE BOOL "Provide the batch GL context")

file(GLOB builtin_modules "${CMAKE_SOURCE_DIR}/modules/*")
foreach(module_path IN LISTS builtin_modules)
    get_filename_component(module "${module_path}" NAME)
    if(EXISTS "${module_path}/${module}.cmake" AND
       NOT module MATCHES "^(core|base|opencl|openmp|devil)$")
        string(TOUPPER "${module}" option)
        set("VRN_MODULE_${option}" OFF CACHE BOOL "Build the ${module} module")
    endif()
endforeach()

set(VRN_MODULE_CORE ON CACHE BOOL "VVD, octree, and processor infrastructure")
set(VRN_MODULE_BASE ON CACHE BOOL "Proxy geometry and entry/exit points")
set(VRN_MODULE_OPENCL ON CACHE BOOL "Native out-of-core raycaster")
set(VRN_MODULE_OPENMP ON CACHE BOOL "Parallel octree construction")
set(VRN_MODULE_DEVIL ON CACHE BOOL "Write rendered images")

set(VRN_CUSTOM_MODULEDIR "${CMAKE_CURRENT_LIST_DIR}/modules" CACHE PATH "CFD batch apps")
set(VRN_MODULE_CFD_BATCH ON CACHE BOOL "Build the CFD disk-octree entry")
