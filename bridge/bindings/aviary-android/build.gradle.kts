plugins {
    id("com.android.library")
    id("maven-publish")
}

group = "com.aviary"
version = file("../../../VERSION").readText().trim()

android {
    namespace = "com.aviary.android"
    compileSdk = 36
    ndkVersion = "30.0.16248370"

    defaultConfig {
        minSdk = 24
        consumerProguardFiles("consumer-rules.pro")
        ndk { abiFilters += listOf("arm64-v8a", "armeabi-v7a", "x86_64") }
        externalNativeBuild { cmake { arguments += "-DANDROID_STL=c++_static" } }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    // The API is the JVM binding's own; only NativeBinding differs here.
    sourceSets.named("main") { java.directories += "../jvm/src" }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    lint {
        abortOnError = true
        error += "NewApi"
    }

    publishing {
        singleVariant("release") { withSourcesJar() }
    }
}

kotlin {
    compilerOptions {
        jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17
    }
}

publishing {
    publications {
        register<MavenPublication>("release") {
            artifactId = "aviary-android"
            afterEvaluate { from(components["release"]) }
            pom {
                name = "aviary-android"
                description = "Aviary for Android: the API and the engine it runs on."
                url = "https://github.com/Crdzbird/aviary"
                licenses {
                    license {
                        name = "MIT"
                    }
                }
            }
        }
    }
}
