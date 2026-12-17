cmake_minimum_required(VERSION 3.24)
project(crash_demos LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /utf-8")

# /Zi = 生成调试信息，/DEBUG 让链接器也生成 PDB
# 没有 PDB，WinDbg 只能看到地址，看不到函数名
add_compile_options(/Zi)
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /Od /Ob0")
add_link_options(/DEBUG)

add_definitions(-DUNICODE -D_UNICODE)

add_executable(crash_nullptr crash_nullptr.cpp)
add_executable(crash_stackoverflow crash_stackoverflow.cpp)
add_executable(crash_heap crash_heap.cpp)

# 堆破坏检测（_CrtCheckMemory）只有在【调试版 CRT】里才有真正的 guard 字节。
# Release 的 CRT 是空实现，永远返回"没问题"。
# 所以这一个目标单独链接 /MDd。
set_property(TARGET crash_heap PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreadedDebugDLL")
target_compile_definitions(crash_heap PRIVATE _DEBUG)
add_executable(crash_deadlock crash_deadlock.cpp)
add_executable(crash_handle_leak crash_handle_leak.cpp)
add_executable(crash_badfn crash_badfn.cpp)
