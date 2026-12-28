# file-format: 1.0.0
cmake_minimum_required(VERSION 3.30)

set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)
set(CMAKE_C_COMPILER_FORCED TRUE)
set(CMAKE_CXX_COMPILER_FORCED TRUE)

include(cmake/target.cmake)
include(cmake/${TOOLCHAIN_FILE})

project(CAN_Host)

add_executable(CAN_Host)
include(cmake/files.cmake)
include(cmake/flags.cmake)
include(cmake/components.cmake)

target_sources(CAN_Host PRIVATE
  bsp/bsp_gpio.c
  bsp/bsp_fdcan.c
  protocol/crc16.c
  protocol/heartbeat_frame.c
  app/can_host.c
)
target_include_directories(CAN_Host PRIVATE bsp protocol app)


