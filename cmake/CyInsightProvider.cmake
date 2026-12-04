# Instrument CyPylor's implementation only. The application owns the shared session.
option(CYPYLOR_TRACE "Enable CyInsightLib instrumentation in CyPylor" OFF)
option(CYPYLOR_FETCH_CYINSIGHTLIB "Fetch the pinned CyInsightLib when tracing needs it" ON)

add_library(cypylor_trace INTERFACE)
target_compile_definitions(cypylor_trace INTERFACE CYPYLOR_TRACE_ENABLED=$<BOOL:${CYPYLOR_TRACE}>)

if(CYPYLOR_TRACE)
    if(NOT TARGET CyInsightLib::CyInsightLib)
        find_package(CyInsightLib 0.1.1 CONFIG QUIET GLOBAL)
    endif()
    if(NOT TARGET CyInsightLib::CyInsightLib)
        if(NOT CYPYLOR_FETCH_CYINSIGHTLIB)
            message(FATAL_ERROR "CYPYLOR_TRACE needs CyInsightLib: provide its target/package or enable CYPYLOR_FETCH_CYINSIGHTLIB")
        endif()
        include(FetchContent)
        FetchContent_Declare(CyInsightLib
            GIT_REPOSITORY https://github.com/MrMybal/CyInsightLib.git
            GIT_TAG bc844721f2c1be0d037cc506be4f7d0d921329a4 # v0.1.1
            GIT_SUBMODULES "")
        function(cypylor_provide_cyinsightlib)
            # Normal variables in a function: do not change another component's build options.
            set(BUILD_SHARED_LIBS ON)
            set(CYINSIGHTLIB_ENABLED ON)
            set(CYINSIGHTLIB_BUILD_TESTS OFF)
            set(CYINSIGHTLIB_BUILD_EXAMPLE OFF)
            set(CYINSIGHTLIB_BUILD_BENCHMARK OFF)
            set(CYINSIGHTLIB_INSTALL OFF)
            FetchContent_MakeAvailable(CyInsightLib)
        endfunction()
        cypylor_provide_cyinsightlib()
    endif()
    if(NOT TARGET CyInsightLib::Headers)
        message(FATAL_ERROR "CyInsightLib must provide CyInsightLib::Headers; use the documented integration revision")
    endif()
    # An imported interface keeps package exports independent of a fetched runtime's
    # private build tree. The installed config recreates this rule against the host package.
    add_library(CyPylor::InsightRuntime INTERFACE IMPORTED GLOBAL)
    set_property(TARGET CyPylor::InsightRuntime PROPERTY INTERFACE_LINK_LIBRARIES CyInsightLib::CyInsightLib)
    get_target_property(_cypylor_insight_type CyInsightLib::CyInsightLib TYPE)
    target_link_libraries(cypylor_trace INTERFACE CyInsightLib::Headers CyPylor::InsightRuntime)
endif()

function(cypylor_apply_tracing TARGET_NAME)
    target_include_directories(${TARGET_NAME} PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../src")
    target_link_libraries(${TARGET_NAME} PRIVATE $<BUILD_INTERFACE:cypylor_trace>)
    if(CYPYLOR_TRACE)
        # Installed static archives still need the application's common runtime.
        target_link_libraries(${TARGET_NAME} PRIVATE CyPylor::InsightRuntime)
    endif()
endfunction()
