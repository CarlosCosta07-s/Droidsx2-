# Política de referências, procedência e licenças

## Direção do projeto

Droidsx2 é um emulador independente para Android. O motor e os adaptadores nativos são implementados dentro deste repositório. Os projetos externos são referências técnicas, não bibliotecas executáveis carregadas pelo aplicativo.

## PCSX2 — referência de emulação

- Repositório: https://github.com/PCSX2/pcsx2
- Código e documentação são estudados para compreender o hardware PS2 e validar decisões de arquitetura.
- Droidsx2 não compila o target desktop, a interface Qt ou a biblioteca do PCSX2.
- Antes de reutilizar ou adaptar qualquer trecho de código, registrar arquivo de origem, commit, autoria, licença e mudanças locais. Preservar notices e cumprir a GPL-3.0-or-later quando aplicável.

## ARMSX2 — referência de Android/ARM64

- Repositório: https://github.com/ARMSX2/ARMSX2
- Submódulo de pesquisa: external/ARMSX2, fixado na revisão 82ebc6e67e0362784e031b786cef1c755de454fb.
- É consultado para estudar NDK/CMake Android, JNI, ciclo de vida de superfície, áudio e otimizações AArch64.
- Não é target CMake, dependência do Gradle, biblioteca JNI, asset de runtime ou núcleo de emulação do Droidsx2.
- Não copiar o host Android inteiro nem assumir que um caminho de build upstream está validado para o Droidsx2.

## Código original

O código em app/src/main/cpp/core e os adaptadores JNI são implementações do Droidsx2. Compartilhar endereços de hardware, formatos e comportamento documentados não torna o código um fork. Se uma otimização ou implementação futura for adaptada de um upstream, sua procedência será declarada no arquivo e nos avisos de terceiros.

## Licenças

O projeto mantém AGPL-3.0 no repositório. PCSX2 e componentes do ARMSX2 têm seus próprios avisos e condições, e as dependências Android podem possuir licenças distintas. Antes de distribuir um binário que contenha código reutilizado, fazer auditoria por componente, manter notices e verificar compatibilidade e obrigações de oferta do código-fonte.

## Conteúdo do usuário

BIOS, jogos e arquivos protegidos não são distribuídos pelo Droidsx2. O aplicativo usa arquivos selecionados pelo usuário.