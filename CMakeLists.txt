cmake_minimum_required(VERSION 4.2.3)

project(joyconSpoofer LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall")

find_package(sdbus-c++ QUIET)
if(NOT sdbus-c++_FOUND)
	message(WARNING "sdbus-c++ not found, fetching from git...")
	include(FetchContent)
	FetchContent_Declare(
		sdbus-c++
		GIT_REPOSITORY https://github.com/Kistler-Group/sdbus-cpp
	)
	FetchContent_MakeAvailable(sdbus-c++)
endif()

set(SDL_UNIX_CONSOLE_BUILD on)
find_package(SDL3 QUIET)
if(NOT SDL3_FOUND)
	message(WARNING "SDL3 not found, fetching from git...")
	include(FetchContent)
	FetchContent_Declare(
		SDL3
		GIT_REPOSITORY https://github.com/libsdl-org/SDL
		GIT_TAG release-3.4.x
	)
	FetchContent_MakeAvailable(SDL3)
endif()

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
	SDL3::SDL3
	ncursesw
	input
	udev
)
