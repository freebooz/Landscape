# 竹林晨径 · 动物模型来源

2026-12-17 获取。下表各模型的发布页均标注 [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/)。请将 GLB 放入本地 `Source/`，文件名和 SHA-256 见 [SHA256SUMS](SHA256SUMS)。仓库不分发模型。

| GLB | 作者或发布站 | 模型与许可页 | 游戏中的动作来源 |
| --- | --- | --- | --- |
| Wolf、Stag、Bull、Fox | Quaternius | [Ultimate Animated Animal Pack](https://quaternius.com/packs/ultimateanimatedanimals.html) | 原骨骼待机、行走、攻击和奔跑，雄鹿与公牛采用顶撞攻击 |
| Wasp、Frog | Quaternius | [Easy Enemy Pack](https://quaternius.com/packs/easyenemy.html) | 黄蜂飞行及攻击，青蛙待机、跳跃及攻击 |
| Bear | Grab3D | [Low Poly Bear](https://grab3d.com/models/animals/low-poly-bear/) | 本项目制作的呼吸、迈步、扑击及奔跑 |
| Boar | Mint | [Wild Boar](https://mint.gg/free-3d-models/wild-boar) | 本项目制作的呼吸、迈步、低头顶撞及冲刺 |
| Eagle | Mint | [Low Poly Eagle](https://mint.gg/free-3d-models/low-poly-eagle) | 本项目制作的展翅、振翅与俯冲 |
| Butterfly | Mint | [Low Poly Butterfly](https://mint.gg/free-3d-models/low-poly-butterfly) | 本项目制作的扇翅、悬停与前扑 |

Quaternius 的六个 GLB 取自 [trebeljahr/quaternius-showcase 的固定版本](https://github.com/trebeljahr/quaternius-showcase/tree/e47a86cdc6a7c57ea8c8e515602953da2e24c50e/public/glb) 中的 `animals_pack` 和 `easy_enemies_pack`。原始模型按[该版本的模型许可表](https://github.com/trebeljahr/quaternius-showcase/blob/e47a86cdc6a7c57ea8c8e515602953da2e24c50e/LICENSES.md)标记。其余四项直接从各自模型页提供的 GLB 下载。

## 移动版处理

- Blender 后台执行 `Bake.py`，转为 X 轴向前、Z 轴向上。根据体型调整尺寸，陆地动物以足底为高度基准，飞行动物以身体中点为基准。对野猪、鹰和蝴蝶减面，将原始底色或贴图色烘焙到各三角面。每种模型的第一个姿势作为静态网格。
- 每个动作 32 帧。依次存放待机、移动、攻击、奔跑四段，缺少奔跑的动物复用普通移动。每个点的 UV0 指向自身在 EXR 贴图内的第一帧。每帧沿 Y 方向增加一个像素，RGB 保存相对首帧的局部位移，单位为厘米。运动数据使用半精度浮点格式，无 mipmap。所有实例共享各物种的网格和动作数据。
- UE 命令行执行 `ImportAnimals.py`，在移动项目的 `/Game/Wildlife` 目录生成 10 个网格、10 张运动贴图和 10 个材质。材质用顶点色和场景光照着色。游戏按照战斗状态推进帧，在切换时短暂混合，冰冻时暂停。模型使用首帧法线，贴图只保存位移。
- 编辑源文件后，在工程根目录执行 `./Android/Build.ps1` 可重建安装包。中间数据在 `Saved/AndroidBuild/Wild` 下。运行时保持游戏原本的仇恨、攻击和碰撞判定逻辑，网格本身不做物理碰撞。


## 复查模型

在 Windows 上执行 `./Android/Build.ps1 -VerifyWildlife` 会在打包前额外运行以下步骤。

1. `CheckMotion.py` 校验十份原始文件的 SHA-256，并抽查 EXR 动作数据能否还原对应姿势。
2. `Validate.py` 在 UE 内读回全部三角形，检查每个顶点的 UV 地址、位置、材质和贴图设置。此步骤启用 Geometry Scripting 插件。
3. `Preview.py` 用 Blender 和系统字体渲染 `Dist/BambooValley-Wildlife-1.8.png`。图中模型为便于观察分别缩放，游戏内的实际相对尺寸与光照以运行时为准。
