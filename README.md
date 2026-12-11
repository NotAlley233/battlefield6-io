<p align="center">
  <img src="docs/deobf.jpg" width="200" alt="DEOBF?">
</p>

> 随手还原了淘宝售卖的战地6辅助，这个程序使用易语言编写验证系统，非常奇异搞笑

# BF6-IO Rebuild

BF6-IO Rebuild 是一个面向 Battlefield 6 的外部 ESP / 自瞄项目，按 BF6-IO 样本的可观察行为重写。项目使用 C++20、Dear ImGui、Direct3D 11 与 DirectComposition，数据源为 BF6-IO 风格的实体记录环，内存读写复用 LtqDrv 内核驱动。

原样本中的卡密、登录、公告、更新、代理、解绑和在线客户端不在本项目范围内。

## 功能

- **ESP**：玩家方框、血量条、骨骼链、距离、遮挡颜色、自瞄圈、瞄准线条。
- **自瞄**：关闭 / 左键 / 右键 / Shift 热键，头部 / 胸部目标点，屏幕范围、世界距离、平滑与 `SendInput` 相对移动。
- **阵营过滤**：F1 切换、F2 复制目标阵营、F3 清零、F4 近距离复制，支持大逃杀模式。
- **菜单**：ImGui 透明 overlay，Home 隐藏 / 显示，End 退出，设置自动保存到 `bf6io.ini`。
- **数据采集**：读取 BF6-IO 记录环 `0xA5B4000` / `0xA5B4008`，解析 0x1C 记录并批量读取骨骼。
- **注入**：139 字节 x64 采集桩重定位、`0x56DDDBB` Hook 安装 / 恢复、阵营立即数同步、Hook 原始字节校验。
- **驱动**：LtqDrv 加载 / 打开 / 读 / 写 / 自测，附带 25 份不同证书的驱动变体。

## 架构

```text
core/                纯逻辑：偏移、记录、GameReader、ESP / 自瞄 / 阵营
driver/              LtqDrv 加载、IOCTL 封装、25 份驱动变体
inject/              139 字节采集桩、Hook、安装 / 恢复
app/                 Win32 + D3D11 + DirectComposition + ImGui overlay
third_party/imgui/   Dear ImGui 1.76（Win32 / DX11 后端）
```

数据流：

```text
bf6.exe 实体更新指令
        │  Hook 0x56DDDBB
        ▼
139 字节采集桩 ──► 记录环 0xA5B4008 / 0xA5B4000
        ▲                    │
        │                    ▼
LtqDrv IOCTL 0x2244C4 ◄── 外部 x64 进程
        │
        ▼
GameReader ──► ESP / 自瞄 / 阵营过滤
```

## 构建

需要 Visual Studio 2022/2026 x64 工具链和 Windows SDK。

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
```

或：

```powershell
.\scripts\Build.ps1
```

产物：

```text
build\app\Release\bf6io_rebuild.exe
build\app\Release\LtqDrv.sys
build\core\Release\bf6io_tests.exe
build\inject\Release\bf6io_payload_tests.exe
```

测试：

```powershell
.\build\core\Release\bf6io_tests.exe
.\build\inject\Release\bf6io_payload_tests.exe
```

## 使用

1. 以管理员身份运行 `bf6io_rebuild.exe`。
2. 启动 Battlefield 6，设置为无边框窗口。
3. 菜单中点击 **Attach / Retry**，程序查找 `bf6.exe`、PID 和模块基址。
4. 点击 **Inject**，写入采集桩和 Hook。
5. 调整 ESP / 自瞄 / 阵营设置。

### 热键

| 按键 | 作用 |
| --- | --- |
| `Home` | 隐藏 / 显示菜单 |
| `End` | 退出并尝试恢复 Hook |
| `F1` | 排除阵营在 1 / 2 之间切换 |
| `F2` | 复制当前候选目标的阵营 |
| `F3` | 排除值清零 |
| `F4` | 近距离分支复制阵营 |
| 自瞄热键 | 关闭 / 左键 / 右键 / Shift，默认右键 |

### 驱动自测

```powershell
.\bf6io_rebuild.exe --self-test
```

默认驱动被目标系统拦截时，可以指定其他变体：

```powershell
.\bf6io_rebuild.exe --driver .\driver\variants\LtqDrv_01_4caa8cbf18f5.sys
```

## 驱动后端

- 设备：`\Device\LtqDevice` / `\??\LtqDevice`
- 读：`0x2244C4`
- 写：`0x2244C8`
- 模块基址：`0x2244CC`（32 位 PEB）/ `0x2244D0`（64 位 PEB）
- 分配 / 释放：`0x2244D4` / `0x2244D8`
- 保护 / 线程 / APC：`0x2244DC`、`0x2244E0`、`0x2244E4`

请求布局：

```c
struct LtqRequest {
    uint64_t pid;       // +0x00
    uint64_t address;   // +0x08
    uint64_t size;      // +0x10
    uint64_t reserved;  // +0x18
    uint64_t flags;     // +0x20
    uint64_t buffer;    // +0x28
};
```

`driver/variants/` 保留 25 份同一驱动、不同证书的副本；`driver/manifest.json` 记录哈希和证书信息。

## 兼容性与限制

- 偏移绑定 Battlefield 6 Steam build `26763170`；游戏更新后 Hook 原始字节校验会失败并拒绝注入。
- 矩阵按行向量实现；相机位置未恢复，距离使用实体群中心近似。
- 骨骼链按数组顺序连接，解剖索引未验证。
- 遮挡字段 `+0x14D0 -> +0x40` 的精确语义未确认；读取失败与真实零值不可区分。
- 子弹追踪未实现（原样本也是空实现）。
- LtqDrv 是第三方签名内核驱动；HVCI、易受攻击驱动黑名单或证书吊销可能阻止加载。驱动缺陷可能导致系统蓝屏，必须先在虚拟机快照中验证。
- `0x2244C0` init 请求的布局尚未确认。样本发送 0x38 字节零缓冲区，但驱动的 init 处理函数会把 `+0x00/+0x08/+0x10/+0x20` 当作 C 字符串指针解引用；全零请求会在内核中产生空指针读，测试机已出现 `0x3B`。程序默认**不发送**该请求。
- 本项目不包含卡密、登录、公告、更新、代理、解绑和在线客户端。

## 第三方与许可

- Dear ImGui：MIT，见 `third_party/imgui/LICENSE.txt`。
- LtqDrv：复用自被分析的 BF6-IO 样本，版权归原发布者；本项目不重新签名，也不声明其所有权。
- 项目源代码使用 MIT 许可证，见 `LICENSE`；该许可证不覆盖 `LtqDrv.sys` 及 `driver/variants/` 中的第三方二进制。
