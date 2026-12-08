# 双开角标隐藏

一个 LSPosed（API 102）模块，用于隐藏小米 HyperOS 4 系统桌面中「应用双开」图标左下角的黄色角标。

## 效果

开启模块后，桌面上的微信、哔哩哔哩等双开应用图标左下角的双开标记（黄色圆底 + 两个白色重叠圆）会消失，和主空间图标一致。

## 为什么需要 native hook

HyperOS 4 的 `com.miui.home` 是 Flutter/Rust 实现的桌面，APK 内**没有 `classes.dex`**，角标也不是 Java 绘制的，而是桌面 APK 里的 PNG 资源：

- `assets/flutter_assets/packages/hyper_theme/assets/default/ic_corp_icon_xspace.png`
- `assets/flutter_assets/packages/rust_maml_sdk/assets/badges/ic_corp_icon_xspace_1x1.png`
- `assets/flutter_assets/packages/rust_maml_sdk/assets/badges/ic_corp_icon_xspace_single.png`

Flutter 通过 native 的 `AAssetManager_open` / `AAsset_getBuffer` / `AAsset_getLength` 读取它们，所以传统 Java/Hook 方式完全无效。

本模块的做法：

1. Java 入口 `HookEntry` 调用 `System.loadLibrary("badgenative")`，触发 LSPosed 的 native 入口。
2. `native_init` 通过 LSPosed 的 `NativeAPIEntries.hookFunc` hook `AAssetManager_open` 等函数。
3. 检测到文件名包含 `xspace` / `badge` / `dual` / `clone` 的资源后，把内容替换为内置的全透明 PNG。

## 安装

1. 安装 [`release/双开角标隐藏-v8.0.apk`](release/双开角标隐藏-v8.0.apk)。
2. 在 LSPosed 中启用模块，作用域勾选 **系统桌面 `com.miui.home`**。
3. 重启桌面或手机即可生效。

已在 Android 17 / HyperOS 4 / `com.miui.home` `RELEASE-8.01.03.311` + LSPosed 2.1.0 (API 102) 上验证通过。

## 目录结构

```
app/src/main/java/          Java 模块入口与旧版 Java 辅助类
app/src/main/res/           中文名称与自适应图标
app/src/main/resources/     LSPosed API 102 描述符
native/badge_native.c       native hook 源码
native/prebuilt/            已编译的 arm64-v8a 库
release/                    已签名的 v8 安装包
```

## 自行构建

详见 [BUILD.md](BUILD.md)。仓库已包含编译所需的 API jar 与预编译 native 库，无需重新配置 NDK。

## 说明

本项目仅用于个人设备上去除双开角标，遵循非商业、学习与研究用途。使用前请确认你所在地区的法律法规与设备保修条款。
