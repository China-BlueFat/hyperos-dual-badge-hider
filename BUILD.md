# 构建说明

工程没有附带 Gradle Wrapper，使用 Android SDK 自带工具手工构建。已在 Windows / JDK 21 / Android SDK Build Tools 35.0.0 下验证。

## 准备

```bash
export ANDROID_HOME=/path/to/Android/Sdk
export JAVA_HOME=/path/to/jdk-17-or-newer
BT="$ANDROID_HOME/build-tools/35.0.0"
AJ="$ANDROID_HOME/platforms/android-35/android.jar"
ROOT=$(pwd)
mkdir -p build/classes build/dex
```

Windows 下 classpath 分隔符用 `;`，Linux/macOS 用 `:`。

## 1. 资源与 Manifest

```bash
"$BT/aapt2.exe" compile --dir app/src/main/res -o build/res.zip
"$BT/aapt2.exe" link -o build/base.apk -I "$AJ" \
  --manifest app/src/main/AndroidManifest.xml \
  --min-sdk-version 30 --target-sdk-version 35 \
  --version-code 8 --version-name 8.0 build/res.zip
```

## 2. Java → DEX

```bash
"$JAVA_HOME/bin/javac" -encoding UTF-8 -source 17 -target 17 \
  -cp "app/libs/api-102.jar;app/libs/androidx-annotation.jar;$AJ" \
  -d build/classes app/src/main/java/com/example/dualicontransparent/*.java

"$JAVA_HOME/bin/jar" cf build/classes.jar -C build/classes .
"$BT/d8.bat" --lib "$AJ" --classpath app/libs/api-102.jar \
  --output build/dex build/classes.jar
```

## 3. 组装 APK

`libbadgenative.so` 使用仓库里预编译好的 arm64-v8a 版本，不需要 NDK。

```bash
python tools/assemble.py build/base.apk build/dex/classes.dex \
  native/prebuilt/arm64-v8a/libbadgenative.so \
  app/src/main/resources/META-INF/xposed build/unsigned.apk
```

## 4. 对齐与签名

native 库按 16KB 对齐并以未压缩方式存储，适配 targetSdk 35 直接从 APK 加载。

```bash
"$BT/zipalign.exe" -f -p 16 build/unsigned.apk build/aligned.apk
"$BT/apksigner.bat" sign \
  --ks "$HOME/.android/debug.keystore" \
  --ks-pass pass:android --key-pass pass:android \
  --ks-key-alias androiddebugkey \
  --v1-signing-enabled true --v2-signing-enabled true \
  --out build/DualIconTransparent-signed.apk build/aligned.apk
"$BT/apksigner.bat" verify build/DualIconTransparent-signed.apk
```

## 重新编译 native 库（可选）

源码在 `native/badge_native.c`，使用 NDK 26 的 clang 编译即可。它不依赖 ShadowHook，只需要 Android 的 `android/asset_manager.h`、`android/log.h` 和 `jni.h`，导出 `native_init` 符号。
