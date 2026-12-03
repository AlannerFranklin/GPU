#pragma once

#include <Windows.h>
#include <string>

// 后台进程追踪：用 ETW 订阅进程启停事件，维护一张 pid -> 进程名 的表。
//
// 【权限】ETW 实时会话需要管理员。
//         proctracker_start() 失败时返回 false，调用方照常运行，
//         只是拿不到 ETW 提供的名字（退回 OpenProcess）。

// 启动后台线程。成功返回 true。
// 失败（通常是没管理员权限）返回 false，且不留任何残留会话。
bool proctracker_start();

// 停止会话、等后台线程退出。没启动成功时调用也无害。
void proctracker_stop();

// 查这个名字。表里没有时返回空字符串 L""。
// 线程安全：主线程读、后台线程写，内部加锁。
std::wstring proctracker_name(DWORD pid);

// 表里现在有多少条记录。用来验证 ETW 事件真的在进来。
size_t proctracker_size();
