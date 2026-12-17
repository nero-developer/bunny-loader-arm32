# Histórico técnico ARM32

## ARMv7 | alterações no código sem validação em aparelho

- ProxyGen e DotnetCall usam 32 palavras de 32 bits para montar chamadas ARM. Argumentos de 64 bits têm alinhamento de duas palavras. Estruturas maiores que quatro bytes usam endereço de retorno. GameCall separa ponteiros, cores de quatro bytes e inteiros de 64 bits.
- NPCs usam eventos de escala e um adaptador em torno da rotina de loot para PreKill e OnKill. O momento desses eventos pode diferir do ARM64.
- TownAttackHooks acompanha a IA de NPCs da cidade para aplicar dano, recuo, tipo e velocidade na criação do projétil. Atraso, gravidade, dispersão, ataques corpo a corpo e desenho ainda não têm equivalência completa.
- ItemDrawHooks chama PreDraw e PostDraw ao redor do desenho de itens e ícones. Permite cancelar o desenho original. Iluminação, origem e escala do ícone são estimadas. Mudanças de rotação e escala no mundo chegam ao PostDraw, mas não ao desenho original.
- Integração do [PR 16 de MantovaniDevTrue](https://github.com/JonataOliveiraa/Bunny-Loader/pull/16), revisão f1784ba7. Inclui Steam Workshop, subpacotes, Zstd, XNB, fontes, sons, traduções e sincronização. NativeApi preserva o tamanho da tabela anterior quando o runtime antigo não oferece ResourceSoundPacks.
- A instalação extrai pacotes em uma pasta temporária antes de substituir a versão instalada. O instalador mantém a cópia anterior durante a troca.

