package dev.bunnyloader.game

import android.content.Context
import java.io.File
import java.io.IOException
import java.util.zip.ZipEntry
import java.util.zip.ZipFile

/**
 * O runtime do jogo que vem DENTRO do Bunny Loader.
 *
 * As `.so` vêm de `src/main/jniLibs/<abi>/`, as classes Java do Unity de
 * `app/libs/unity-classes.jar` e os dados do jogo de `assets/bin/Data/` no APK
 * base. A Unity abre alguns desses dados por mmap; colocá-los só em um asset
 * split não funciona. Não há outro pacote para hospedar nem caminho de APK
 * alheio: `nativeLibraryDir` e `sourceDir` são deste processo.
 *
 * É por isso que este arquivo é tão curto comparado ao [GameFiles] que ele
 * substitui: quase tudo lá existia só para contornar o fato de os binários
 * viverem em outro app.
 *
 * Sem interface com uma implementação só: quando (e se) aparecer uma segunda
 * fonte de runtime, extrair a interface é mecânico.
 */
object BundledRuntime {
    /** Ordem de dependência; a libunity precisa da libmain. */
    private val LIBS = listOf("main", "unity", "il2cpp")

    /** Versão que esta build carrega. Confira contra o que o jogo reporta. */
    const val VERSION_NAME = "1.4.5.8.6"
    const val VERSION_CODE = 301720L

    fun libDir(ctx: Context): File = File(ctx.applicationInfo.nativeLibraryDir)

    /**
     * O runtime está nesta build?
     *
     * Um APK de desenvolvimento sem os arquivos integrados compila e instala
     * normalmente — e só descobriria o problema num SIGSEGV dentro da Unity.
     * Melhor dizer isso na cara.
     */
    fun isPresent(ctx: Context): Boolean = File(libDir(ctx), "libil2cpp.so").isFile

    fun unityJavaCheck(ctx: Context): String? {
        val required = listOf(
            "com.unity3d.player.NativeLoader",
            "com.unity3d.player.UnityPlayer",
        )
        val missing = required.filter { name ->
            try {
                Class.forName(name, false, ctx.classLoader)
                false
            } catch (_: ClassNotFoundException) {
                true
            }
        }
        return missing.takeIf { it.isNotEmpty() }?.let {
            "Missing Unity Java classes: ${it.joinToString()}. Add the matching app/libs/unity-classes.jar."
        }
    }

    fun unityDataCheck(ctx: Context): String? {
        val required = listOf(
            "assets/bin/Data/data.unity3d",
            "assets/bin/Data/resources.resource",
            "assets/bin/Data/unity default resources",
            "assets/bin/Data/unity_app_guid",
            "assets/bin/Data/ScriptingAssemblies.json",
            "assets/bin/Data/Managed/Metadata/global-metadata.dat",
        )
        return try {
            ZipFile(ctx.applicationInfo.sourceDir).use { apk ->
                for (path in required) {
                    val entry = apk.getEntry(path)
                        ?: return "Missing Unity data in the base APK: $path. " +
                            "Unity cannot load these files from an asset split."
                    if (entry.size == 0L) return "Unity data asset is empty: $path"
                    if (path.endsWith(".unity3d") || path.endsWith(".resource")) {
                        if (entry.method != ZipEntry.STORED) {
                            return "Unity data asset must be uncompressed in the base APK: $path"
                        }
                    }
                }
                null
            }
        } catch (e: IOException) {
            "Unable to inspect Unity data in the base APK: ${e.message}"
        }
    }

    /**
     * Carrega a pilha nativa do jogo.
     *
     * Por nome, e não por caminho absoluto: as libs estão no nosso próprio
     * `nativeLibraryDir`, que já está no caminho de busca do ClassLoader. Era
     * justamente o que não dava para fazer com os binários do outro app.
     *
     * @return null se tudo carregou; senão a descrição do primeiro erro.
     */
    fun load(): String? {
        for (name in LIBS) {
            try {
                System.loadLibrary(name)
            } catch (t: Throwable) {
                return "lib$name.so: ${t.javaClass.simpleName}: ${t.message}"
            }
        }
        return null
    }

    /**
     * A libunity integrada não pode depender da libpairipcore.
     *
     * Checagem de sanidade da build, não de segurança: se alguém integrar por
     * engano os binários da build da Play (com PairIP), o sintoma seria um
     * SIGSEGV do anti-tamper no meio do boot da Unity. Aqui vira mensagem.
     */
    fun pairipCheck(ctx: Context): String? {
        val unity = File(libDir(ctx), "libunity.so")
        if (!unity.isFile) return "libunity.so missing"
        val deps = ElfInfo.needed(unity)
        if (deps.isEmpty()) return null  // ELF ilegível: não é motivo para barrar
        return if (deps.any { it == "libpairipcore.so" }) {
            "the bundled libunity depends on libpairipcore.so - wrong runtime in this build"
        } else {
            null
        }
    }

    /** Listagem para a trilha de boot. */
    fun describe(ctx: Context): String =
        libDir(ctx).listFiles()?.filter { it.name.endsWith(".so") }?.sortedBy { it.name }
            ?.joinToString(", ") { "${it.name}=${it.length()}" }
            ?: "(nativeLibraryDir empty or unreadable)"
}
