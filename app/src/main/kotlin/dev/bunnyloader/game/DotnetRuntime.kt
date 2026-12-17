package dev.bunnyloader.game

import android.content.Context
import android.os.Process
import java.io.File

/**
 * O runtime .NET dos mods C#.
 *
 * Os assemblies vêm em `assets/dotnet/<RID>/`, separados porque CoreLib e
 * outras bibliotecas gerenciadas são compiladas para cada runtime. O Mono só
 * os abre por caminho de arquivo: antes de o jogo subir, vão para
 * `filesDir/dotnet`. As libs nativas ficam em `nativeLibraryDir`.
 */
object DotnetRuntime {
    private const val FOLDER = "dotnet"
    private const val STAMP = ".stamp"
    internal val assetFolder: String
        get() = "$FOLDER/${if (Process.is64Bit()) "android-arm64" else "android-arm"}"

    /** A pasta pronta, ou "" se este APK saiu sem o runtime (`-Pbl.csharp=false`). */
    fun prepare(ctx: Context): String {
        val names = ctx.assets.list(assetFolder).orEmpty()
        if (names.isEmpty()) return ""
        loadCrypto()
        val dir = File(ctx.filesDir, FOLDER)
        val stamp = ctx.packageManager.getPackageInfo(ctx.packageName, 0).lastUpdateTime.toString()
        val stampFile = File(dir, STAMP)
        if (stampFile.isFile && stampFile.readText() == stamp) return dir.absolutePath
        dir.deleteRecursively()
        dir.mkdirs()
        for (name in names) {
            ctx.assets.open("$assetFolder/$name").use { input ->
                File(dir, name).outputStream().use { input.copyTo(it) }
            }
        }
        stampFile.writeText(stamp)
        return dir.absolutePath
    }

    /**
     * A criptografia do .NET no Android (o compilador dos mods com fontes usa
     * SHA-1 e SHA-256). O Mono a abre com dlopen, que não chama o JNI_OnLoad
     * dela; carregada daqui, ele roda e acha as classes Java dela pelo class
     * loader do app.
     */
    private fun loadCrypto() {
        try {
            System.loadLibrary("System.Security.Cryptography.Native.Android")
        } catch (_: UnsatisfiedLinkError) {
            // APK sem ela: os hashes do .NET lançam DllNotFoundException.
        }
    }
}
