package com.aviary.android

import kotlin.concurrent.thread

/**
 * Loads the engine ahead of its first use. Optional: `aviary.Aviary` loads it
 * when needed, and [AviaryStartup] starts [preload] when the app launches.
 */
object AviaryLoader {

    /** True once the engine is loaded. */
    @JvmStatic
    @Volatile
    var isReady: Boolean = false
        private set

    /** Loads the engine on the calling thread. False when it cannot be loaded. */
    @JvmStatic
    fun ensureLoaded(): Boolean {
        if (isReady) return true
        return try {
            System.loadLibrary("aviary_jni")
            isReady = true
            true
        } catch (_: UnsatisfiedLinkError) {
            false
        }
    }

    /** Loads the engine on a background thread, which then calls [onReady]. */
    @JvmStatic
    @JvmOverloads
    fun preload(onReady: ((Boolean) -> Unit)? = null) {
        thread(name = "aviary-preload", isDaemon = true) {
            val ready = ensureLoaded()
            onReady?.invoke(ready)
        }
    }
}
