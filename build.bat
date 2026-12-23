@echo off
rem Bien dich bang g++ (MinGW-w64/MSYS2), khong can CMake. Ket qua: build\ftpclient.exe
setlocal
cd /d "%~dp0"
if not exist build mkdir build
set SOURCES=src/main.cpp src/net/TcpSocket.cpp src/ftp/FtpReply.cpp src/ftp/ControlConnection.cpp src/ftp/FtpClient.cpp src/ui/CommandParser.cpp src/ui/Console.cpp src/ui/CommandLineInterface.cpp
g++ -std=c++17 -O2 -Wall -Wextra -D_WIN32_WINNT=0x0601 -Isrc %SOURCES% -o build/ftpclient.exe -static -lws2_32
if errorlevel 1 exit /b 1
echo Da tao build\ftpclient.exe
