cmake_minimum_required(VERSION 3.16)
project(FtpClient VERSION 1.0 LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "Chuong trinh dung Winsock nen chi bien dich tren Windows.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(ftpcore STATIC
    src/net/TcpSocket.cpp
    src/ftp/FtpReply.cpp
    src/ftp/ControlConnection.cpp
    src/ftp/FtpClient.cpp
    src/ui/CommandParser.cpp
    src/ui/Console.cpp
    src/ui/CommandLineInterface.cpp)
target_include_directories(ftpcore PUBLIC src)
target_link_libraries(ftpcore PUBLIC ws2_32)
target_compile_definitions(ftpcore PUBLIC NOMINMAX _WIN32_WINNT=0x0601)
if(MSVC)
    target_compile_options(ftpcore PUBLIC /W4 /utf-8)
else()
    target_compile_options(ftpcore PUBLIC -Wall -Wextra -Wpedantic)
    target_link_options(ftpcore PUBLIC -static)
endif()

add_executable(ftpclient src/main.cpp)
target_link_libraries(ftpclient PRIVATE ftpcore)

enable_testing()
add_executable(unit_tests tests/unit_tests.cpp)
target_link_libraries(unit_tests PRIVATE ftpcore)
add_test(NAME unit_tests COMMAND unit_tests)
