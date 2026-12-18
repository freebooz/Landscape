# 竹林晨径

本仓库保存 UE 5.9 项目配置、Android 战斗代码、构建脚本及本地浏览器串流代码。关卡、美术资源和打包产物单独保管。仅克隆源码无法运行场景或生成完整 APK。

## 准备资源

1. 恢复原工程的 `Content/`，包括 `Maps/AlpineValley.umap`、第三人称角色、输入、材质、植被和其他关卡依赖。
2. Android 构建还需要横屏启动图 `Android/Launch.png` 和 `Android/Wildlife/Source/` 中的十个 GLB。参见[模型来源与文件名](Android/Wildlife/README.md)。
3. 将原特效资源放在工程的同级目录 `VFXTestProjects` 或通过环境变量 `VFX_ROOT` 指定根目录。构建会读取其中的 `Content/Frostbolt`、`MagicAttack/Content/Emberbolt` 和 `ArcaneMissiles/Content/ArcaneMissiles`。

## Android

Windows 开发环境使用 UE 5.9 Preview 2、Android SDK 36、NDK 27.2、JDK 17、Blender 5.2 和装有 NumPy 的 Python 3。配置 `ANDROID_HOME` 和 `JAVA_HOME`，在项目根目录运行 `./Android/Build.ps1`。使用 `-Engine` 指定引擎的 Engine 目录，使用 `-Blender` 指定 Blender 可执行文件。开发包输出至 `Dist/BambooValley-Android-arm64.apk`。

移动端源文件在 `Android/Source/BambooValley/`。生命和魔法条由 `Vitals.inl` 绘制，技能消耗和恢复参数在 `BambooValley.cpp` 中，触控布局见 `ThumbControls.inl`。护盾、治疗冷却与怪物重生时间见 `Android/DefaultGame.ini`。

## 本地浏览器

安装 Node.js 后运行 `npm ci --prefix Browser`。设置 `UE_EDITOR` 指向 UnrealEditor.exe，运行 `StartBrowser.cmd` 启动本地 Pixel Streaming，使用 `StopBrowser.cmd` 结束。浏览器显示桌面关卡，移动端战斗模块只在 Android 加载。
