cmake_minimum_required(VERSION 3.5.0)

project(rtptest)

add_executable(rtptest src/main.cpp)

include_directories(include)

find_package(OpenCV REQUIRED)

find_package(Threads REQUIRED)

include_directories(${OpenCV_INCLUDE_DIRS})

target_link_libraries(rtptest 
    ${OpenCV_LIBS} 
    Threads::Threads
)
