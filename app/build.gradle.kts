plugins {
    id("com.android.application")
}

android {
    namespace = "com.example.dualicontransparent"
    compileSdk = 35

    defaultConfig {
        applicationId = "com.example.dualicontransparent"
        minSdk = 30
        targetSdk = 35
        versionCode = 1
        versionName = "1.0"
    }

    buildTypes {
        release {
            isMinifyEnabled = false
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

dependencies {
    compileOnly(files("libs/api-102.jar", "libs/androidx-annotation.jar"))
}
