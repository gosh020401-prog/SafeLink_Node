# file-format: 1.0.0
cmake_minimum_required(VERSION 3.30)

set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)
set(CMAKE_C_COMPILER_FORCED TRUE)
set(CMAKE_CXX_COMPILER_FORCED TRUE)

include(cmake/target.cmake)
include(cmake/${TOOLCHAIN_FILE})

project(SafeLink_Node)
option(SAFELINK_PI_GPIO_UART "Use USART1 (PB14/PB15) for Raspberry Pi traffic" ON)
add_executable(SafeLink_Node)
include(cmake/files.cmake)
include(cmake/flags.cmake)
include(cmake/components.cmake)

# Stubs to be able to add compiler flag overrides, e.g. -Os
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
  # Add additional source files here
  bsp/bsp_gpio.c
  bsp/bsp_iwdg.c
  bsp/bsp_uart.c
  bsp/bsp_exti.c
  bsp/bsp_fdcan.c
  bsp/ring_buffer.c
  app/app.c
  app/fsm.c
  app/heartbeat.c
  app/arbitration.c
  protocol/packet.c
  protocol/crc16.c
)

target_include_directories(${CMAKE_PROJECT_NAME} PUBLIC
  # Add additional include directories here
  bsp
  app
  protocol
)

target_compile_definitions(${CMAKE_PROJECT_NAME} PUBLIC
  SAFELINK_PI_GPIO_UART=$<BOOL:${SAFELINK_PI_GPIO_UART}>
)

target_compile_options(${CMAKE_PROJECT_NAME} PUBLIC
  # Add additional compiler flags here
)

target_link_options(${CMAKE_PROJECT_NAME} PUBLIC
  # Add additional linker flags here
)

target_link_directories(${CMAKE_PROJECT_NAME} PUBLIC
  # Add additional linker search directories here
)

target_link_libraries(${CMAKE_PROJECT_NAME} PUBLIC
  # Add additional linker libraries here
)
