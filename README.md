# BF6-IO Rebuild

独立目录、独立 git 的 BF6-IO 功能等价重建项目。**不包含卡密/登录/网络验证**；驱动直接复用原样本内嵌的 `LtqDrv`。

## 已实现

- x64 Win32 + D3D11 + DirectComposition + Dear ImGui 透明 overlay；
- 读取 BF6-IO 记录环（`0xA5B4000` / `0xA5B4008`）并还原实体；
- ESP：玩家方框、血量、骨骼链、距离、遮挡颜色、自瞄圈、瞄准线条；
- 自瞄：热键、头部/胸部、屏幕范围、距离、平滑、`SendInput`；
- 阵营过滤：F1 切换、F2 复制目标阵营、F3 清零、F4 近距离复制、大逃杀模式；
- 菜单默认值、范围、热键与 `docs/BF6-IO-FEATURES.md` 对齐；
- LtqDrv 加载/打开/读/写/自测；
- 采集桩 139 字节 payload 重定位、Hook 安装/恢复、阵营立即数同步；
- 核心逻辑与 payload 的单元测试。

## 不包含

- 卡密、登录、公告、更新、代理、解绑、在线客户端；
- 子弹追踪（原样本启用/停用函数为空函数，本项目只保留灰显说明）；
- 原生玩家枚举（数据源是 BF6-IO 采集桩的记录环）；
- 驱动源码（只有签名二进制）。

## 目录

```text
core/                纯逻辑：偏移、记录、读取、ESP/自瞄/阵营
driver/              LtqDrv.sys + 25 个变体 + 加载/IOCTL 封装
inject/              139 字节采集桩、Hook、安装器
app/                 Win32/D3D11/ImGui overlay、菜单、数据线程、自瞄
third_party/imgui/   Dear ImGui 1.76（含 Win32/DX11 后端）
```

## 构建

需要 Visual Studio 2022/2026 x64 工具链、Windows SDK。

```powershell
cmake -S C:\dev\bf6io-rebuild -B C:\dev\bf6io-rebuild\build -G "Visual Studio 18 2026" -A x64
cmake --build C:\dev\bf6io-rebuild\build --config Release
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
C:\dev\bf6io-rebuild\build\core\Release\bf6io_tests.exe
C:\dev\bf6io-rebuild\build\inject\Release\bf6io_payload_tests.exe
```

## 运行

`bf6io_rebuild.exe` 的 manifest 要求管理员权限。启动后会：

1. 尝试打开 `\\.\LtqDevice`；没有则复制 `LtqDrv.sys` 到 `C:\Windows\System32\drivers\Bf6IoRebuild.sys` 并创建/启动 `Bf6IoRebuild` 服务；
2. 显示 overlay 菜单；
3. 点“Attach / Retry”查找 `bf6.exe`、读取 PID 和模块基址；
4. 点“Inject”在游戏 `.text` 写采集桩和 Hook；
5. 数据线程每 100 ms 读记录环；ESP/自瞄按菜单设置工作。

热键：

- `Home` 隐藏/显示菜单；
- `End` 退出（会尝试恢复 Hook）；
- `F1` 切换阵营 1/2；
- `F2` 复制当前候选目标阵营；
- `F3` 排除值清零；
- `F4` 近距离分支复制阵营；
- 自瞄热键：关闭/左键/右键/Shift，默认右键。

驱动自测（不碰游戏）：

```powershell
C:\dev\bf6io-rebuild\build\app\Release\bf6io_rebuild.exe --self-test
```

如果默认变体被拦截，可显式指定另一份驱动：

```powershell
C:\dev\bf6io-rebuild\build\app\Release\bf6io_rebuild.exe --driver C:\dev\bf6io-rebuild\driver\variants\LtqDrv_01_4caa8cbf18f5.sys
```

它会读/写当前进程的已知缓冲区，验证 IOCTL 请求布局。若失败，先检查管理员权限、驱动签名/黑名单、`\\.\LtqDevice` 是否可打开。

## 驱动复用

- 设备：`\Device\LtqDevice` / `\??\LtqDevice`
- IOCTL：`0x2244C4` 读、`0x2244C8` 写、`0x2244CC/0x2244D0` 模块基址、`0x2244D4/0x2244D8` 分配/释放、`0x2244E0/0x2244E4` 线程/APC
- 请求布局（`core/include/bf6io/ltq_ioctl.hpp`）：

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

`driver/variants/` 保留了 25 份不同证书的同一驱动；`driver/manifest.json` 记录哈希和证书。默认使用 `driver/LtqDrv.sys`（`LtqDrv_00`）。如果目标系统拦截某一份，可替换为其他变体。

风险：

- 25 份证书不等于一定可加载；HVCI、易受攻击驱动黑名单、证书吊销都可能拦截；
- 驱动包含 APC/线程创建/对象回调能力，任何越界或并发错误都可能蓝屏；
- IOCTL 的 `+0x18`/`+0x20` 语义仍需运行时确认；
- 在测试机/靶场先用 `--self-test`，不要在含有未保存工作的生产机直接加载。

## 已知限制

- 偏移绑定 Steam build `26763170`；游戏更新后 Hook 原始字节校验会失败并拒绝注入。
- 矩阵按行向量实现；若实际是列向量，`core` 的 `world_to_screen` 需要切换 `MatrixLayout::ColumnVector`。
- 相机位置未恢复，ESP 距离/自瞄距离使用实体群中心近似；自瞄范围（屏幕像素）是主筛选条件。
- 骨骼链只是按数组顺序连接，解剖索引未验证。
- 遮挡字段 `+0x14D0 -> +0x40` 语义未实测；读取失败与真实 0 不可区分。
- 记录环可能读到过期记录；数据线程只保留前 32 个实体。
- 子弹追踪未实现。

## 与原始 BF6-IO 的差异

| 项目 | 原始 | 本项目 |
| --- | --- | --- |
| 架构 | x86 主程序 + x64 采集桩 | x64 主程序 + x64 采集桩 |
| 菜单 | ImGui 1.76 | ImGui 1.76 |
| 卡密 | 有 | 无 |
| 驱动 | 内嵌 25 份 | 复用 25 份 |
| 数据源 | 记录环 | 记录环 |
| 子弹追踪 | UI + 空实现 | 灰显，不启用 |
| 渲染 | ImGui + Direct2D/DWrite | ImGui draw list |
| 配置 | 自动保存 | `bf6io.ini` |

## 验证状态

- `bf6io_core_tests`：通过（矩阵、记录、遮挡、血量、自瞄、阵营、平滑）。
- `bf6io_payload_tests`：通过（139 字节偏移、重定位、Hook）。
- `bf6io_rebuild.exe`：构建通过；驱动加载/读写在无管理员环境下未运行（`NOT RUN`）。
- 实机注入/ESP/自瞄：未运行（需要游戏、管理员和驱动加载）。
