package dev.bunnyloader.mods

/**
 * O tipo de um pacote, pelo `type` do manifesto. Só separa as listas do
 * launcher (Explorar e Pacotes). Texturas carregam PNGs e fontes, Fonts/,
 * ambas sem arquivo JavaScript.
 *
 * O manifesto pode escrever em inglês ou português, no singular ou plural:
 * quem faz pacote não deveria ter de adivinhar a grafia. O que não bate com
 * nada é mod, o mesmo que não escrever o campo.
 */
enum class PackType(val label: String) {
    MOD("Mods"),
    TEXTURE("Textures"),
    FONT("Fonts"),
    SOUND("Sounds");

    companion object {
        private val ALIASES = mapOf(
            "texture" to TEXTURE, "textures" to TEXTURE, "textura" to TEXTURE, "texturas" to TEXTURE,
            "resourcepack" to TEXTURE, "resource-pack" to TEXTURE,
            "font" to FONT, "fonts" to FONT, "fonte" to FONT, "fontes" to FONT,
            "sound" to SOUND, "sounds" to SOUND, "som" to SOUND, "sons" to SOUND,
            "audio" to SOUND, "music" to SOUND, "musica" to SOUND, "música" to SOUND,
        )

        /** Todos os tipos de um resource pack misto ("texture+sound"). */
        fun kinds(type: String): Set<PackType> {
            val tokens = type.lowercase().split('+', ',', ';', ' ').map { it.trim() }.filter { it.isNotEmpty() }
            return tokens.mapNotNull { ALIASES[it] }.toSet().ifEmpty { setOf(MOD) }
        }

        /**
         * Tipo principal do pacote. Som vem primeiro: pack de música/som
         * costuma trazer uma imagem de capa junto, e classificá-lo como
         * textura escondia o pack da aba Sons. O misto continua aparecendo
         * nas outras abas via [kinds].
         */
        fun of(type: String): PackType {
            val kinds = kinds(type)
            return when {
                SOUND in kinds -> SOUND
                TEXTURE in kinds -> TEXTURE
                FONT in kinds -> FONT
                else -> MOD
            }
        }
    }
}
