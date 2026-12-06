# BF6-IO 核心还原骨架

这是 BF6-IO 游戏侧功能的**可构建核心库**，只包含与反汇编证据直接对应的纯逻辑：

- 偏移与记录布局（`include/bf6io/offsets.hpp`、`records.hpp`）；
- 矩阵读取与世界坐标投影（`GameReader::read_matrix`、`world_to_screen`）；
- 实体/记录读取（`GameReader::read_actor`、`read_records`、`read_record_actor`）；
- ESP 数值计算（方框、血量比例、距离、遮挡颜色）；
- 自瞄候选筛选与平滑；
- 阵营过滤 F1/F2/F3/F4；
- LtqDrv IOCTL 常量与请求布局（仅头文件，未实现设备打开）。

本目录只包含纯逻辑；D3D11/ImGui overlay、驱动加载和游戏注入在仓库根目录的 `app/`、`driver/`、`inject/`，总览见根目录 `README.md`。

## 构建

```powershell
cmake -S C:\dev\bf6io-rebuild -B C:\dev\bf6io-rebuild\build -G "Visual Studio 18 2026" -A x64
cmake --build C:\dev\bf6io-rebuild\build --config Release
C:\dev\bf6io-rebuild\build\core\Release\bf6io_tests.exe
```

## 测试覆盖

- `EntityRecord` 必须为 0x1C；
- 矩阵链 `B+0xA24C430 -> +0x60 -> +0x480`；
- 世界坐标投影到 800x600 中心；
- 实体 team/health/position/bones/visibility 读取；
- `state == 0` -> 遮挡，`state != 0` -> 可见；
- 血量 1..199 有效性；
- 记录环读取与记录还原；
- 自瞄选择屏幕中心最近目标、FOV 过滤、遮挡排除；
- 阵营 F1/F2/F3/F4 与 BR 门控；
- 平滑除数。

## 边界

偏移绑定 Steam build `26763170`，`runtime_verified=false`。矩阵布局按行向量实现，若游戏实际使用列向量，切换 `MatrixLayout::ColumnVector`。骨骼索引与解剖名未验证；`compute_box` 只是可测试的近似实现，不等于 BF6-IO 原绘制。
