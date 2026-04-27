cmake_minimum_required(VERSION 4.2.3)

project(joyconSpoofer LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall")

find_package(sdbus-c++ REQUIRED)

add_executable(
	${PROJECT_NAME}
	src/main.cpp
	src/BluezProfile.cpp
	src/BluezAgent.cpp
	src/bluetoothSocket.c
	src/Controller.cpp
	src/BluezDbus.cpp
	src/MessageQueue.cpp
	src/KeyboardInput.cpp
)
target_link_libraries(
	${PROJECT_NAME} PRIVATE
	SDBusCpp::sdbus-c++
	bluetooth
	SDL3
	ncursesw
	input
	udev
)
