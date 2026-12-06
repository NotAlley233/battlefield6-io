#pragma once

#include <cstdint>

// 从内嵌 x64 驱动 LtqDrv 的 IOCTL 分发器恢复：
//   DriverEntry -> 0x1400026F0 -> IRP 分发 0x140002790
//   IO_STACK_LOCATION +0x18 = IoControlCode
//   +0x00 PID, +0x08 目标地址, +0x10 大小, +0x20 flags, +0x28 用户输出/输入缓冲区
//
// 这里只放常量与请求布局；实际打开 \Device\LtqDevice 与 DeviceIoControl 的
// 实现需要按目标 Windows 版本做运行时验证。字段 +0x18/+0x20 的精确语义
// 仍需结合用户态包装函数确认。
namespace bf6io::ltq {

constexpr std::uint32_t kIoctlInit        = 0x2244C0;
constexpr std::uint32_t kIoctlRead        = 0x2244C4;
constexpr std::uint32_t kIoctlWrite       = 0x2244C8;
constexpr std::uint32_t kIoctlModule32    = 0x2244CC;
constexpr std::uint32_t kIoctlModule64    = 0x2244D0;
constexpr std::uint32_t kIoctlAlloc       = 0x2244D4;
constexpr std::uint32_t kIoctlFree        = 0x2244D8;
constexpr std::uint32_t kIoctlProtect     = 0x2244DC;
constexpr std::uint32_t kIoctlThreadApc   = 0x2244E0;
constexpr std::uint32_t kIoctlThreadCreate = 0x2244E4;

#pragma pack(push, 1)
struct Request {
    std::uint64_t pid;      // +0x00
    std::uint64_t address;  // +0x08
    std::uint64_t size;     // +0x10
    std::uint64_t reserved; // +0x18（用途待确认）
    std::uint64_t flags;    // +0x20（校验/标志，待确认）
    std::uint64_t buffer;   // +0x28 用户态输入/输出缓冲区
};
#pragma pack(pop)

static_assert(sizeof(Request) == 0x30, "LtqDrv request layout");

}  // namespace bf6io::ltq
