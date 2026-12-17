#!/usr/bin/env bash
# Publishes aviary-android to an empty Maven repository, then builds a shrunk
# release app that depends on it, installs the app and reads what it logs.
# Usage: ANDROID_HOME=<sdk> android_package_test.sh [device serial]
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
LIBRARY="$ROOT/bridge/bindings/aviary-android"
VERSION="$(tr -d '[:space:]' < "$ROOT/VERSION")"
SERIAL="${1:-}"
: "${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
"$LIBRARY/gradlew" -q -p "$LIBRARY" lintRelease publishToMavenLocal "-Dmaven.repo.local=$WORK/repository"

APP="$WORK/app"
mkdir -p "$APP/src/main/java/app"
cat > "$APP/settings.gradle.kts" <<KTS
pluginManagement {
    repositories { google(); mavenCentral(); gradlePluginPortal() }
    plugins { $(grep -o 'id("com.android.library") version "[^"]*"' "$LIBRARY/settings.gradle.kts" | sed 's/library/application/') }
}
dependencyResolutionManagement {
    repositories { maven { url = uri("$WORK/repository") }; google(); mavenCentral() }
}
rootProject.name = "consumer"
KTS
cat > "$APP/build.gradle.kts" <<KTS
plugins { id("com.android.application") }
android {
    namespace = "app"
    compileSdk = 36
    defaultConfig { applicationId = "aviary.consumer"; minSdk = 24; targetSdk = 36 }
    buildTypes.named("release") {
        isMinifyEnabled = true
        signingConfig = signingConfigs.getByName("debug")
        proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"))
    }
}
dependencies { implementation("com.aviary:aviary-android:$VERSION") }
KTS
cat > "$APP/src/main/AndroidManifest.xml" <<'XML'
<manifest xmlns:android="http://schemas.android.com/apk/res/android">
  <application android:label="consumer">
    <activity android:name=".MainActivity" android:exported="true">
      <intent-filter>
        <action android:name="android.intent.action.MAIN"/>
        <category android:name="android.intent.category.LAUNCHER"/>
      </intent-filter>
    </activity>
  </application>
</manifest>
XML
cat > "$APP/src/main/java/app/MainActivity.java" <<'JAVA'
package app;

import android.app.Activity;
import android.os.Bundle;
import android.util.Log;
import aviary.Aviary;
import aviary.AviaryException;
import java.math.BigInteger;

public final class MainActivity extends Activity {
    private int events;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        try (Aviary aviary = new Aviary(); Aviary.Node node = aviary.createNode(1)) {
            String digest = new BigInteger(1, aviary.hash("abc".getBytes())).toString(16);
            node.setEventHook(json -> events++);
            Aviary.Account alice = node.newAccount();
            node.credit(alice.address(), 100);
            node.submitTransfer(alice.secret(), new byte[32], 40, 0);
            long height = node.produceBlock(1);
            Log.i("AviaryConsumer", digest + " " + height + " " + node.balance(alice.address()) + " " + (events > 0)
                    + " " + failure(aviary));
        }
    }

    private static String failure(Aviary aviary) {
        try {
            aviary.restoreNode(new byte[8]);
            return "none";
        } catch (AviaryException e) {
            return e.status().toString();
        }
    }
}
JAVA
"$LIBRARY/gradlew" -q -p "$APP" assembleRelease
APK="$APP/build/outputs/apk/release/app-release.apk"
[[ -f "$APK" ]] || APK="$(find "$APP/build/outputs/apk" -name '*.apk' | head -1)"
echo "app built ($(wc -c < "$APK" | tr -d ' ') bytes with both architectures)"
[[ -n "$SERIAL" ]] || { echo "no device given, the app was not run"; exit 0; }

device() { "$ANDROID_HOME/platform-tools/adb" -s "$SERIAL" "$@"; }
device logcat -c
device install -r "$APK" > /dev/null
device shell am start -W -n aviary.consumer/app.MainActivity > /dev/null
WANT="6437b3ac38465133ffb63b75273a8db548c558465d79db03fd359c6cd5bd9d85 1 60 true BAD_INPUT"
GOT=""
for _ in $(seq 1 30); do
  GOT="$(device logcat -d -v raw -s AviaryConsumer:I | grep -v '^-' | tr -d '\r' | tail -1 || true)"
  [[ -z "$GOT" ]] || break
  sleep 1
done
device uninstall aviary.consumer > /dev/null
[[ "$GOT" == "$WANT" ]] || { echo "ERROR: the app logged '$GOT'" >&2; device logcat -d -v brief | grep AndroidRuntime | tail -20 >&2; exit 1; }
echo "app run on API $(device shell getprop ro.build.version.sdk | tr -d '\r')"
