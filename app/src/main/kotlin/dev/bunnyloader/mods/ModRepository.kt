package dev.bunnyloader.mods

import android.content.Context
import android.net.Uri
import android.provider.OpenableColumns
import kotlinx.serialization.json.Json
import kotlinx.serialization.encodeToString
import kotlinx.serialization.decodeFromString
import java.io.File
import java.io.FilterInputStream
import java.io.InputStream
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

/**
 * Os mods instalados, em `Android/data/com.bunnyloader/bunny_packs/<uid>/` — a
 * mesma pasta de onde o núcleo nativo carrega. Importar é desempacotar ali; não
 * há segundo lugar nem índice paralelo que possa discordar do disco.
 *
 * Fica no armazenamento externo do app, ao lado de `Players/` e `Worlds/`, de
 * propósito: dá para abrir num gerenciador de arquivos (ou `adb push`), mexer
 * no `main.js` ou numa textura e só reabrir o jogo. Pasta colada ali à mão
 * aparece na lista como qualquer pacote importado.
 *
 * Um pacote é um zip (`.bl`, `.bmod` ou `.zip`). O conteúdo esperado está em
 * Catalog.Companion.
 */
class ModRepository(private val context: Context) {
    val modsDir: File = packsDir(context).also { migrateFrom(File(context.filesDir, "mods"), it) }
    private val prefs = context.getSharedPreferences("mods", Context.MODE_PRIVATE)
    private val orderPrefs = context.getSharedPreferences("mod_order", Context.MODE_PRIVATE)
    private val json = Json { ignoreUnknownKeys = true }

    /**
     * Ordenada pela escolha do usuario; sem escolha, pelo uid.
     *
     * A ordem de carga vira a ordem da CADEIA de hooks: quando dois mods
     * hookam o mesmo metodo, o primeiro carregado roda por fora e decide se o
     * segundo chega a rodar. Deixar isso a cargo do `listFiles()` faria dois
     * aparelhos se comportarem diferente com os mesmos mods.
     *
     * Pasta sem uid valido e ignorada aqui, e nao so recusada no import: o
     * disco pode ter sobra de uma versao anterior, e o que esta funcao devolve
     * e exatamente a lista que vai para o nucleo nativo carregar.
     */
    fun list(): List<ModManifest> {
        val found = modsDir.listFiles().orEmpty()
        .filter { it.isDirectory && !it.name.startsWith('.') }
        .mapNotNull { dir -> readManifest(dir)?.let { dir to it } }
        .filter { (_, m) -> m.hasValidUid }
        .filter { (_, m) -> m.uid != dev.bunnyloader.Arm32Sodium.UID || dev.bunnyloader.Arm32Sodium.supported }
        .mapNotNull { (dir, m) -> reclassify(dir, m).takeIf { settle(dir, it) } }
        .distinctBy { it.uid }
        val saved = savedOrder()
        val byUid = found.associateBy { it.uid }
        val enabled = enabledUids(found)
        return ModOrder.resolve(found.map { it.uid }, saved, enabled).map { byUid.getValue(it) }
    }

    fun savedOrder(): List<String> = runCatching {
        json.decodeFromString<List<String>>(orderPrefs.getString("uids", "[]") ?: "[]")
    }.getOrDefault(emptyList())

    fun saveOrder(order: List<String>) {
        orderPrefs.edit().putString("uids", json.encodeToString(order)).apply()
    }

    fun move(uid: String, direction: Int) {
        val packages = list()
        val current = packages.map { it.uid }
        val changed = ModOrder.move(current, uid, direction, enabledUids(packages))
        if (changed != current) {
            orderPrefs.edit().putString("uids", json.encodeToString(changed)).apply()
        }
    }

    fun moveTo(uid: String, targetUid: String) {
        val packages = list()
        val current = packages.map { it.uid }
        val changed = ModOrder.moveTo(current, uid, targetUid, enabledUids(packages))
        if (changed != current) {
            orderPrefs.edit().putString("uids", json.encodeToString(changed)).apply()
        }
    }

    private fun enabledUids(packages: List<ModManifest>): Set<String> =
        packages.filter { !it.isOutdated && isEnabled(it.uid) }.map { it.uid }.toSet()

    /**
     * Pasta colada à mão com outro nome (`bunny_packs/MeuMod/`) vira
     * `bunny_packs/<uid>/`: é por esse nome que o núcleo carrega e a lista
     * acha o pacote. Antes ela entrava na contagem de ligados, mas não
     * aparecia na lista nem carregava. Se já existe a pasta do uid, a cópia
     * fica de fora (a do uid vale).
     */
    private fun settle(dir: File, manifest: ModManifest): Boolean {
        if (dir.name == manifest.uid) return true
        val target = File(modsDir, manifest.uid)
        if (target.exists()) return false
        return dir.renameTo(target)
    }

    /**
     * Pack antigo importado como textura mas com som/música dentro (a capa
     * icon.png contava como textura) é reclassificado pelas pastas reais,
     * sem precisar reimportar. Só resource pack; mod com código não mexe.
     */
    private fun reclassify(dir: File, manifest: ModManifest): ModManifest {
        if (manifest.packType == PackType.MOD) return manifest
        val kinds = buildList {
            if (TexturePackFiles.hasSounds(dir)) add("sound")
            if (TexturePackFiles.hasImages(dir)) add("texture")
            if (TexturePackFiles.hasFonts(dir)) add("font")
        }
        if (kinds.isEmpty()) return manifest
        val type = kinds.joinToString("+")
        val category = when (kinds.first()) {
            "sound" -> "Sons"
            "texture" -> "Texturas"
            else -> "Fontes"
        }
        if (manifest.type == type && manifest.category == category) return manifest
        val fixed = manifest.copy(type = type, category = category)
        runCatching {
            val target = Catalog.MANIFESTS.map { File(dir, it) }.firstOrNull { it.isFile }
                ?: File(dir, Catalog.MANIFESTS.first())
            val part = File(dir, ".manifest.json.part")
            part.writeText(json.encodeToString(fixed))
            if (!part.renameTo(target)) {
                part.copyTo(target, overwrite = true); part.delete()
            }
        }
        return fixed
    }

    /** Um subpack oferecido para escolha na importação. */
    data class SubpackChoice(
        val relPath: String,
        val name: String,
        val author: String,
        val version: String,
        val installed: Boolean,
        /** Motivo de não poder instalar; null quando está válido. */
        val error: String?,
    )

    class StagedPackage internal constructor(
        val manifest: ModManifest,
        val installed: ModManifest?,
        internal val root: File,
        internal val temp: File,
        /** Vazio no pacote comum; com vários subpacks, um item por subpack. */
        val choices: List<SubpackChoice> = emptyList(),
        internal val subpackManifests: Map<String, ModManifest> = emptyMap(),
        internal val subpackDirs: Map<String, File> = emptyMap(),
    )

    fun import(uri: Uri): Result<ModManifest> = stage(uri).mapCatching { commitStaged(it) }

    /** O mesmo import, para um pacote já no disco (o que o RemoteCatalog baixou). */
    fun import(file: File, validate: (ModManifest) -> Unit = {}): Result<ModManifest> =
        stage(file, validate).mapCatching { commitStaged(it) }

    /** Sem UI para escolher, subpacks válidos entram todos; a UI usa stage(). */
    private fun commitStaged(staged: StagedPackage): ModManifest =
        if (staged.choices.isEmpty()) {
            commit(staged).getOrThrow()
        } else {
            commitSubpacks(
                staged,
                staged.choices.filter { it.error == null }.map { it.relPath }.toSet(),
            ).getOrThrow().first()
        }

    /** Desempacota e confere; onProgress vai de 0 a 1 (o tamanho vem do seletor). */
    fun stage(uri: Uri, onProgress: (Float) -> Unit = {}): Result<StagedPackage> =
        stageFrom(sizeOf(uri), onProgress = onProgress) { context.contentResolver.openInputStream(uri) }

    fun stage(
        file: File,
        validate: (ModManifest) -> Unit = {},
        onProgress: (Float) -> Unit = {},
        steamId: String? = null,
        resourcePackOnly: Boolean = false,
        steamPreview: ByteArray? = null,
    ): Result<StagedPackage> =
        stageFrom(file.length(), validate, onProgress, steamId, resourcePackOnly, steamPreview) {
            file.inputStream()
        }

    private fun sizeOf(uri: Uri): Long = runCatching {
        context.contentResolver.query(uri, arrayOf(OpenableColumns.SIZE), null, null, null)?.use { c ->
            if (c.moveToFirst() && !c.isNull(0)) c.getLong(0) else -1L
        } ?: -1L
    }.getOrDefault(-1L)

    /**
     * Desempacota num diretório temporário primeiro: se o zip não tiver
     * manifesto, ou pedir uma versão do loader que não existe, nada chega na
     * lista — em vez de deixar meio mod instalado e o jogo carregar pela
     * metade no próximo boot.
     *
     * O temporário fica DENTRO de bunny_packs (pasta oculta, que a lista
     * ignora): o pacote pronto entra no lugar com um rename, sem copiar tudo
     * de novo do armazenamento interno para o externo.
     */
    private fun stageFrom(
        size: Long,
        validate: (ModManifest) -> Unit = {},
        onProgress: (Float) -> Unit = {},
        steamId: String? = null,
        resourcePackOnly: Boolean = false,
        steamPreview: ByteArray? = null,
        open: () -> InputStream?,
    ): Result<StagedPackage> = runCatching {
        require(size <= PackageZip.MAX_COMPRESSED_BYTES) {
            "o pacote passa de ${PackageZip.MAX_COMPRESSED_BYTES / (1024 * 1024)} MB"
        }
        val temp = stagingDir()
        try {
            onProgress(0f)
            val entries = open()
                ?.let { raw -> CountingInputStream(raw) { read -> if (size > 0) onProgress(UNZIP_SHARE * read / size) } }
                ?.use { PackageZip.extract(it, temp) }
                ?: error("não consegui abrir o arquivo")
            require(entries > 0) {
                "isto não é um pacote: o arquivo precisa ser um zip (.bl, .bmod ou .zip) com " +
                    "manifest.json e o mod na raiz"
            }
            onProgress(UNZIP_SHARE)

            // Alguns compactadores põem tudo dentro de uma pasta com o nome do
            // pacote. Se a raiz só tem um diretório e o manifesto está lá, sobe um
            // nível — senão o mod instalaria com um andar a mais e não carregaria.
            val root = TexturePackFiles.importRoot(temp)
            // Pacote Bunny (manifest na raiz) segue como sempre. Sem manifest,
            // vários pack.json = subpacks para escolher; um só = pack comum,
            // mesmo que ele esteja numa subpasta com arquivos extras ao lado.
            val subpacks = if (Catalog.MANIFESTS.any { File(root, it).isFile }) {
                emptyList()
            } else {
                TexturePackFiles.discoverSubpacks(root)
            }
            if (subpacks.size > 1) {
                return@runCatching stageSubpacks(
                    root, temp, subpacks, validate, steamId, resourcePackOnly, steamPreview,
                )
            }
            val packRoot = subpacks.singleOrNull()?.dir ?: root
            TexturePackFiles.convertPcPack(packRoot, steamId = steamId)
            if (steamId != null) TexturePackFiles.installSteamIcon(packRoot, steamPreview)

            val manifest = readManifest(packRoot)
                ?: error("pacote sem ${Catalog.MANIFESTS.first()}")
            checkManifest(packRoot, manifest, resourcePackOnly)

            // Admission runs before replacing an existing installation.
            validate(manifest)
            val installedDir = dirOf(manifest.uid)
            val installed = installedDir?.let { readManifest(it) }
            // Backfill já no reimport: mesmo se o usuário cancelar a
            // atualização, o pack instalado sem ícone ganha o preview.
            if (steamId != null && installedDir != null) {
                TexturePackFiles.installSteamIcon(installedDir, steamPreview)
            }
            StagedPackage(manifest, installed, packRoot, temp)
        } catch (e: Throwable) {
            temp.deleteRecursively()
            throw e
        }
    }

    private fun checkManifest(root: File, manifest: ModManifest, resourcePackOnly: Boolean) {
        require(manifest.uid != dev.bunnyloader.Arm32Sodium.UID) { "ARM32 Sodium is bundled with the launcher" }
        require(manifest.hasValidUid) {
            if (manifest.uid.isBlank()) {
                "pacote sem uid. Todo mod precisa de um uid emitido pelo site " +
                    "do Bunny Loader — sem ele não dá para saber se isto é uma " +
                    "atualização do seu mod ou o mod de outra pessoa."
            } else {
                "uid inválido: \"${manifest.uid}\". O formato é um UUID " +
                    "minúsculo, como dfac5a5e-dd9a-4e57-a306-4147d34693cd."
            }
        }
        require(manifest.id.isNotBlank()) { "manifesto sem id" }
        require(manifest.blVersion <= BL_VERSION) {
            "o pacote pede o Bunny Loader ${manifest.blVersion}; este é o $BL_VERSION"
        }
        require(!manifest.isOutdated) {
            "pacote do formato antigo (blVersion ${manifest.blVersion}). O Bunny Loader $BL_VERSION " +
                "pede a classe Mod em <id>.cs (ou <id>.dll) e Assets/, Common/, Content/ na raiz: " +
                "peça ao autor uma versão nova."
        }
        if (resourcePackOnly) {
            require(manifest.packType != PackType.MOD) {
                "isto não é um resource pack de textura/fonte/som; download da Steam " +
                    "não instala mod com código"
            }
        }
        if (manifest.packType == PackType.TEXTURE) {
            require(TexturePackFiles.hasImages(root)) { "pacote de textura sem PNGs em Images/" }
        } else if (manifest.packType == PackType.FONT) {
            require(TexturePackFiles.hasFonts(root)) { "pacote de fonte sem .json em Fonts/" }
        } else if (manifest.packType == PackType.SOUND) {
            require(TexturePackFiles.hasSounds(root)) {
                "pacote de som sem .wav/.ogg/.mp3 em Sounds/ ou Music/"
            }
        } else {
            require(ModSources.ID.matches(manifest.id)) { "o id do mod deve ser um nome de classe C# (${manifest.id})" }
            require(entryOf(root) != null) { "pacote sem ${manifest.id}.cs ou ${manifest.id}.dll na raiz" }
        }
    }

    /**
     * Converte cada subpack no staging e devolve as escolhas. Subpack
     * inválido não derruba os outros: entra na lista com o motivo e não
     * pode ser marcado. Só falha tudo se nenhum subpack prestar.
     */
    private fun stageSubpacks(
        root: File,
        temp: File,
        subpacks: List<TexturePackFiles.Subpack>,
        validate: (ModManifest) -> Unit,
        steamId: String?,
        resourcePackOnly: Boolean,
        steamPreview: ByteArray?,
    ): StagedPackage {
        val manifests = mutableMapOf<String, ModManifest>()
        val errors = mutableMapOf<String, String>()
        // Do mais fundo para a raiz: converter um pai mexe no Content dele,
        // nunca no subpack filho já convertido.
        for (sub in subpacks.sortedByDescending { it.relPath.count { c -> c == '/' } }) {
            runCatching {
                val manifest = TexturePackFiles.convertPcPack(
                    sub.dir, identitySuffix = sub.relPath, steamId = steamId,
                ) ?: error("subpack sem pack.json válido")
                if (steamId != null) TexturePackFiles.installSteamIcon(sub.dir, steamPreview)
                checkManifest(sub.dir, manifest, resourcePackOnly = true)
                validate(manifest)
                manifest
            }.onSuccess { manifests[sub.relPath] = it }
                .onFailure { errors[sub.relPath] = it.message ?: "subpack inválido" }
        }
        val choices = subpacks.map { sub ->
            val manifest = manifests[sub.relPath]
            SubpackChoice(
                relPath = sub.relPath,
                name = manifest?.name ?: sub.name,
                author = manifest?.author ?: sub.author,
                version = manifest?.version ?: sub.version,
                installed = manifest != null && dirOf(manifest.uid) != null,
                error = errors[sub.relPath],
            )
        }
        // Backfill dos subpacks já instalados sem ícone, mesmo se a
        // escolha for cancelada depois.
        if (steamId != null) {
            for (manifest in manifests.values) {
                dirOf(manifest.uid)?.let { TexturePackFiles.installSteamIcon(it, steamPreview) }
            }
        }
        val first = subpacks.firstNotNullOfOrNull { manifests[it.relPath] }
            ?: error(
                "nenhum subpack válido neste pacote: " +
                    choices.joinToString("; ") { "${it.name}: ${it.error}" },
            )
        return StagedPackage(
            manifest = first,
            installed = null,
            root = root,
            temp = temp,
            choices = choices,
            subpackManifests = manifests,
            subpackDirs = subpacks.associate { it.relPath to it.dir },
        )
    }

    fun commit(staged: StagedPackage): Result<ModManifest> = runCatching {
        require(staged.choices.isEmpty()) { "pacote com subpacks pede commitSubpacks" }
        try {
            commitRoot(staged.root, staged.manifest, updateOrder = true)
            staged.manifest
        } finally {
            staged.temp.deleteRecursively()
        }
    }

    /**
     * Instala os subpacks marcados, cada um como pacote próprio (liga/
     * desliga e ordem separados). Quem já estava instalado é substituído
     * no lugar, mantendo ligado/desligado e posição; os novos entram na
     * frente na ordem da lista (primeiro = maior prioridade de textura).
     */
    fun commitSubpacks(
        staged: StagedPackage,
        selected: Set<String>,
    ): Result<List<ModManifest>> = runCatching {
        try {
            val chosen = staged.choices.filter { it.relPath in selected && it.error == null }
            require(chosen.isNotEmpty()) { "nenhum subpack marcado para instalar" }
            val saved = savedOrder()
            // Mais fundo primeiro: tira o filho de dentro do pai antes de
            // mover o pai; subpack não marcado dentro de um marcado é podado.
            for (choice in chosen.sortedByDescending { it.relPath.count { c -> c == '/' } }) {
                val dir = staged.subpackDirs.getValue(choice.relPath)
                val manifest = staged.subpackManifests.getValue(choice.relPath)
                for ((rel, other) in staged.subpackDirs) {
                    if (rel != choice.relPath && other.exists() &&
                        other.canonicalPath.startsWith(dir.canonicalPath + File.separator)
                    ) {
                        other.deleteRecursively()
                    }
                }
                commitRoot(dir, manifest, updateOrder = false)
            }
            val newUids = chosen.map { staged.subpackManifests.getValue(it.relPath).uid }
                .filter { it !in saved }
            if (newUids.isNotEmpty()) saveOrder(newUids + saved)
            chosen.map { staged.subpackManifests.getValue(it.relPath) }
        } finally {
            staged.temp.deleteRecursively()
        }
    }

    private fun commitRoot(dir: File, manifest: ModManifest, updateOrder: Boolean) {
        val target = File(modsDir, manifest.uid)
        val isNew = !target.exists()
        val old = File(modsDir, ".old-${manifest.uid}")
        val incoming = File(modsDir, ".incoming-" + java.util.UUID.randomUUID())
        try {
            if (!dir.renameTo(incoming)) dir.copyRecursively(incoming)
            if (old.exists()) {
                check(target.exists()) { "backup de instalação pendente" }
                check(old.deleteRecursively()) { "não consegui remover o backup anterior" }
            }
            if (!isNew) check(target.renameTo(old)) { "não consegui guardar o pacote anterior" }
            if (!incoming.renameTo(target)) {
                if (!isNew) check(old.renameTo(target)) { "pacote anterior salvo em ${old.name}" }
                error("não consegui instalar o pacote")
            }
            if (!isNew) old.deleteRecursively()
        } finally {
            incoming.deleteRecursively()
        }
        if (updateOrder && isNew) {
            saveOrder(listOf(manifest.uid) + savedOrder().filter { it != manifest.uid })
        }
    }

    fun discard(staged: StagedPackage) {
        staged.temp.deleteRecursively()
    }

    private fun stagingDir(): File {
        val dir = File(context.cacheDir, "import-" + java.util.UUID.randomUUID())
        check(dir.mkdir()) { "não consegui criar a pasta de importação" }
        return dir
    }

    /** Conta os bytes lidos do arquivo (o zip comprimido) para o progresso. */
    private class CountingInputStream(input: InputStream, private val onRead: (Long) -> Unit) : FilterInputStream(input) {
        private var count = 0L
        private var reported = 0L

        override fun read(): Int = super.read().also { if (it >= 0) advance(1) }

        override fun read(b: ByteArray, off: Int, len: Int): Int =
            super.read(b, off, len).also { if (it > 0) advance(it.toLong()) }

        private fun advance(n: Long) {
            count += n
            // Um aviso a cada 64 KB basta para a barra andar sem afogar a UI.
            if (count - reported >= 64 * 1024) {
                reported = count
                onRead(count)
            }
        }
    }

    /** Empacota o estado atual da pasta do mod como um ZIP .bl reimportável. */
    fun export(uid: String, uri: Uri): Result<Unit> = runCatching {
        val dir = requireNotNull(dirOf(uid)) { "mod $uid não encontrado" }
        require(readManifest(dir)?.uid == uid) { "manifesto inválido de $uid" }
        val base = dir.canonicalFile
        val files = dir.walkTopDown().filter { it.isFile }.sortedBy { it.path }.toList()
        require(files.isNotEmpty()) { "pasta do mod vazia" }
        files.forEach { file ->
            require(file.canonicalPath.startsWith(base.path + File.separator)) {
                "arquivo fora da pasta do mod: ${file.name}"
            }
        }
        val stream = requireNotNull(context.contentResolver.openOutputStream(uri, "wt")) {
            "não consegui criar o arquivo"
        }
        stream.use { output ->
            ZipOutputStream(output).use { zip ->
                files.forEach { file ->
                    val name = dir.toPath().relativize(file.toPath()).toString()
                        .replace(File.separatorChar, '/')
                    zip.putNextEntry(ZipEntry(name))
                    file.inputStream().use { it.copyTo(zip) }
                    zip.closeEntry()
                }
            }
        }
    }

    fun setEnabled(id: String, enabled: Boolean) {
        prefs.edit().putBoolean(id, enabled).apply()
    }
    /**
     * Um mod sem escolha registrada segue o padrao das Configuracoes. E o que
     * faz "Ligar ao instalar" valer para o proximo pacote sem precisar varrer
     * a lista inteira gravando preferencia para cada um.
     */
    fun isEnabled(id: String): Boolean = prefs.getBoolean(id, defaultEnabled)

    private val defaultEnabled: Boolean
        get() = context.getSharedPreferences("settings", Context.MODE_PRIVATE)
            .getBoolean("enableOnInstall", true)
    /**
     * O que vai para o núcleo nativo: `uid=entry` para mods, `uid=@texture`
     * para PNGs sem codigo e `uid=@font` para fontes (Fonts/).
     *
     * Os dois juntos na mesma entrada, e não em duas listas alinhadas por
     * índice, que é uma dessincronização esperando acontecer. O núcleo parte
     * no primeiro `=`.
     */
    fun enabledSpecs(): List<String> =
        list().filter { !it.isOutdated && isEnabled(it.uid) }.mapNotNull { m -> nativeEntry(m)?.let { "${m.uid}=$it" } }

    fun enabledSourceBuilds(): List<SourceBuild> {
        val mods = list().filter { !it.isOutdated && isEnabled(it.uid) && it.packType == PackType.MOD }
        val byUid = mods.associateBy { it.uid }
        val order = ModOrder.dependenciesFirst(
            mods.map { it.uid },
            mods.associate { it.uid to it.id },
            mods.associate { it.uid to it.dependencies },
        )
        val outputs = mutableListOf<Pair<ModManifest, String>>()
        val builds = mutableListOf<SourceBuild>()
        for (m in order.map(byUid::getValue)) {
            val dir = dirOf(m.uid) ?: continue
            val entry = entryOf(dir) ?: continue
            val source = entry.extension.equals("cs", ignoreCase = true)
            if (source) {
                val references = outputs.filter { (other, _) -> other.uid in m.dependencies || other.id in m.dependencies }
                    .map { it.second }
                builds += SourceBuild(m.id, entry.path, references)
            }
            outputs += m to if (source) File(dir, "bin/${m.id}.dll").path else entry.path
        }
        return builds
    }

    fun modAssemblies(): List<File> = list()
        .filter { !it.isOutdated && it.packType == PackType.MOD }
        .mapNotNull { m ->
            val dir = dirOf(m.uid) ?: return@mapNotNull null
            val entry = entryOf(dir) ?: return@mapNotNull null
            val dll = if (entry.extension.equals("cs", ignoreCase = true)) File(dir, "bin/${m.id}.dll") else entry
            dll.takeIf { it.isFile && it.extension.equals("dll", ignoreCase = true) }
        }

    fun nativeEntry(m: ModManifest): String? {
        if (m.packType == PackType.MOD) return entryName(m.uid)
        val dir = dirOf(m.uid)
        val kinds = buildList {
            if (dir != null && TexturePackFiles.hasSounds(dir)) add("sound")
            if (dir != null && TexturePackFiles.hasImages(dir)) add("texture")
            if (dir != null && TexturePackFiles.hasFonts(dir)) add("font")
        }.ifEmpty {
            listOf(when (m.packType) {
                PackType.SOUND -> "sound"
                PackType.FONT -> "font"
                else -> "texture"
            })
        }
        return "@" + kinds.joinToString("+")
    }

    /** O nome do arquivo de entrada do mod no disco (`MyMod.dll` ou `MyMod.cs`). */
    fun entryName(uid: String): String? = dirOf(uid)?.let { entryOf(it)?.name }

    /** O pacote esta no disco: script de mod, imagens de textura ou fontes no lugar. */
    fun hasEntry(uid: String): Boolean {
        val dir = dirOf(uid) ?: return false
        if (uid == dev.bunnyloader.Arm32Sodium.UID) {
            return dev.bunnyloader.Arm32Sodium.supported && readManifest(dir)?.uid == uid
        }
        return entryOf(dir) != null
    }

    private fun entryOf(dir: File): File? {
        val m = readManifest(dir) ?: return null
        if (m.uid == dev.bunnyloader.Arm32Sodium.UID) return null
        if (m.packType == PackType.TEXTURE) return TexturePackFiles.images(dir)?.takeIf { TexturePackFiles.hasImages(dir) }
        if (m.packType == PackType.FONT) return TexturePackFiles.fonts(dir)?.takeIf { TexturePackFiles.hasFonts(dir) }
        if (m.packType == PackType.SOUND) {
            return (TexturePackFiles.sounds(dir) ?: TexturePackFiles.music(dir))
                ?.takeIf { TexturePackFiles.hasSounds(dir) }
        }
        return m.entryNames.firstNotNullOfOrNull { name ->
            resolvePackagePath(dir.path, true, name)?.let(::File)?.takeIf { it.isFile }
        }
    }

    private fun readManifest(dir: File): ModManifest? = Catalog.MANIFESTS
        .map { File(dir, it) }
        .firstOrNull { it.isFile }
        ?.let { f -> runCatching { json.decodeFromString<ModManifest>(f.readText()) }.getOrNull() }

    fun dirOf(uid: String): File? = File(modsDir, uid).takeIf { it.isDirectory }

    fun nameOf(uid: String): String? = dirOf(uid)?.let(::readManifest)?.let { it.name.ifBlank { it.id } }

    companion object {
        const val BL_VERSION = 3
        /** A extração é quase todo o trabalho do import: o resto (conferir, mover) é o fim da barra. */
        private const val UNZIP_SHARE = 0.95f
        const val MIN_BL_VERSION = 3
        const val PACKS_DIR = "bunny_packs"

        /**
         * `Android/data/<pacote>/bunny_packs`. getExternalFilesDir aponta para
         * `.../<pacote>/files`; o pai é a pasta do app, a mesma dos saves. Sem
         * armazenamento externo (raro), cai na pasta interna.
         */
        fun packsDir(context: Context): File {
            val base = context.getExternalFilesDir(null)?.parentFile ?: context.filesDir
            return File(base, PACKS_DIR).apply { mkdirs() }
        }

        /**
         * Até 2026-09-24 os mods moravam em `filesDir/mods`, invisível para o
         * usuário. Muda uma vez: o que já existe no destino ganha (é mais novo).
         */
        private fun migrateFrom(old: File, target: File) {
            val children = old.listFiles() ?: return
            for (dir in children) {
                val dest = File(target, dir.name)
                if (!dest.exists() && !dir.renameTo(dest)) {
                    dir.copyRecursively(dest, overwrite = true)
                }
            }
            old.deleteRecursively()
        }
    }
}
