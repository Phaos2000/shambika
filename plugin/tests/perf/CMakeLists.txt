cmake_minimum_required(VERSION 3.22)
project(ShambikaPerf LANGUAGES C CXX)
include(CTest)
set(AMBIKA_BUILD_PLUGIN OFF CACHE BOOL "")
add_subdirectory("${SHAMBIKA_SOURCE}/plugin" plugin)
add_executable(cpu_check cpu.cc)
target_compile_features(cpu_check PRIVATE cxx_std_20)
target_link_libraries(cpu_check PRIVATE ambika_engine)

add_executable(live_oversampling_check live_oversampling_check.cc)
target_compile_features(live_oversampling_check PRIVATE cxx_std_20)
target_link_libraries(live_oversampling_check PRIVATE ambika_engine)

find_package(Threads REQUIRED)
add_executable(session_capacity session_capacity.cc)
target_compile_features(session_capacity PRIVATE cxx_std_20)
target_link_libraries(session_capacity PRIVATE ambika_engine Threads::Threads)

add_executable(realtime_check realtime_check.cc)
target_compile_features(realtime_check PRIVATE cxx_std_20)
target_link_libraries(realtime_check PRIVATE ambika_engine)

# Test-only dispatch switch; ordinary production builds do not define it.
option(AMBIKA_TEST_TWO_LANE_POLICY "Compare partially occupied filter batches" OFF)
if(AMBIKA_TEST_TWO_LANE_POLICY)
  target_compile_definitions(ambika_engine PRIVATE AMBIKA_TEST_TWO_LANE_POLICY=1)
endif()

if(APPLE OR CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
  add_executable(ambika_macos_smr4_probe macos_smr4_probe.cc)
  target_compile_features(ambika_macos_smr4_probe PRIVATE cxx_std_20)
  target_link_libraries(ambika_macos_smr4_probe PRIVATE ambika_engine)
endif()

if(APPLE OR CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
  add_executable(ambika_macos_arm64_transition_probe macos_arm64_transition_probe.cc)
  target_compile_features(ambika_macos_arm64_transition_probe PRIVATE cxx_std_20)
  target_link_libraries(ambika_macos_arm64_transition_probe PRIVATE ambika_engine)
endif()
