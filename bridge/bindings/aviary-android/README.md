# aviary-android

Aviary for Android apps that do not use Flutter, as one AAR. It carries the
engine and the same Java API as the [JVM binding](../jvm/README.md), compiled
from the same source files. Nothing else has to be installed.

- Android 7 (API 24) and later, on 64-bit and 32-bit ARM and on x86_64
- no dependencies other than the Kotlin standard library
- ready for R8: the rules it needs are inside the AAR

## Use it

```kotlin
dependencies {
    implementation("com.aviary:aviary-android:<version>")
}
```

```kotlin
import aviary.Aviary

Aviary().use { aviary ->
    aviary.createNode(1).use { node ->
        val alice = node.newAccount()
        node.credit(alice.address(), 100)
        node.submitTransfer(alice.secret(), ByteArray(32), 40, 0)
        node.produceBlock(1)
        println(node.balance(alice.address()))
    }
}
```

The [surface and the lifetimes](../jvm/README.md#surface) are those of the JVM
binding. Calls run on the calling thread, so keep long ones (sealing with a
passphrase, producing large blocks) off the main thread. An exception thrown
inside a callback goes to the thread's uncaught exception handler, which on
Android ends the app.

## Loading

The engine loads on first use. To keep that off the main thread, the AAR
registers a `ContentProvider`, `AviaryStartup`, that loads it in the background
when the app launches. `AviaryLoader.preload { ready -> }` does the same on
demand, and `AviaryLoader.isReady` tells whether it is loaded. An app that does
not want the provider can remove it in its manifest:

```xml
<provider
  android:name="com.aviary.android.AviaryStartup"
  android:authorities="${applicationId}.aviary-startup"
  tools:node="remove" />
```

## Build and publish

Needs the Android SDK with NDK 30.0.16248370 and CMake 3.22.1.

```bash
./gradlew assembleRelease
```

```bash
./gradlew publishToMavenLocal
```

`scripts/ci/android_package_test.sh <device serial>` publishes the library to an
empty repository, builds a shrunk app that depends on it and runs that app.

`src/main/java` holds the JNI side of the API and `src/main/cpp` the native half.
The table of functions is generated from the names the API uses, so a function
that is missing from `bridge/aviary_c.h` fails the build.
