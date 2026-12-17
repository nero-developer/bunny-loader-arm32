# ARMv7 Mod Port

Port não oficial baseado no [Bunny Loader](https://github.com/JonataOliveiraa/Bunny-Loader) para Android de 32 bits (armeabi-v7a). O foco é executar mods em aparelhos como o Galaxy A13. Este repositório publica o código em desenvolvimento, sem APK, arquivos de Terraria ou chaves de assinatura.

## Compatibilidade

Em uma versão anterior, o usuário relatou que Improved Movement e Lights and Shadows funcionaram. Homeward Journey apresentou erro na rotina de loot e a seta de Boss Cursor ainda não foi confirmada. A revisão atual não foi compilada nem testada. Não há garantia de compatibilidade universal.

O port inclui ajustes de navegação e rolagem do catálogo, geração de chamadas C# para ARM32, eventos de NPCs e desenho de itens. Veja as limitações por evento no [histórico técnico](CHANGELOG.md).

## Preparação local no Windows

Use JDK 17, Android SDK 34, NDK 30.0.16248370 e .NET SDK conforme [global.json](global.json). Configure o Android SDK em local.properties. A compilação depende de arquivos locais obtidos da sua própria cópia do jogo. Não misture versões ou arquiteturas.

- Em app/src/main/jniLibs/armeabi-v7a/ coloque libmain.so, libunity.so, libil2cpp.so e libGNS_Wrapper.so.
- Em terraria1456_assets/src/main/assets/ mantenha os dados da mesma versão, incluindo bin/Data/Managed/Metadata/global-metadata.dat.
- Em refs/DummyDll/ coloque as referências ARM32 para o gerador, inclusive Assembly-CSharp.dll. As classes Unity ficam em app/libs/unity-classes.jar.
- Para assinar uma release local, configure storeFile, storePassword, keyAlias e keyPassword em keystore.properties. Nunca publique esse arquivo.

Com os pré-requisitos locais, use o PowerShell na raiz. A opção arm32Only seleciona ponteiros de quatro bytes no gerador.

```powershell
.\gradlew.bat :app:assembleRelease "-Pbl.arm32Only=true" --max-workers=1 --no-parallel
```

## Créditos e distribuição

Projeto original de [JonataOliveiraa e colaboradores](https://github.com/JonataOliveiraa/Bunny-Loader). Integração do [Steam Workshop e pacotes de recursos](docs/resource-packs-steam-subpacks.md) baseada no [trabalho de MantovaniDevTrue](https://github.com/JonataOliveiraa/Bunny-Loader/pull/16). Adaptação ARMv7 mantida por nero-developer.

Uso não comercial conforme [LICENSE.md](LICENSE.md). Consulte os [avisos de terceiros](THIRD_PARTY_NOTICES.md) e a [política de marcas](TRADEMARKS.md). O código preserva recursos do projeto original para uso local. Antes de distribuir um aplicativo modificado, use nome, ícone, arte e identificador próprios conforme a política do projeto. Este port não é uma distribuição oficial.
