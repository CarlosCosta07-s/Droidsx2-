# Integração do PCSX2

## Fonte de referência

- Repositório: https://github.com/PCSX2/pcsx2
- Documentação do projeto: https://github.com/PCSX2/pcsx2/blob/master/pcsx2/Docs/README.md
- Licença upstream: https://github.com/PCSX2/pcsx2/blob/master/COPYING.GPLv3
- Informações de propriedade intelectual: https://pcsx2.net/intellectualproperty/

A documentação upstream identifica o PCSX2 como um emulador para Windows, Linux e macOS e declara a licença GPL 3.0. A árvore CMake separa `common` e `pcsx2`; a construção de `pcsx2-qt` é condicionada a `ENABLE_QT_UI`. O target principal do núcleo declara C++17. Essa separação é a base para criar um host Android sem carregar a interface Qt.

## Não confundir build com port

Conseguir compilar um target C++ para Android não significa que o emulador esteja portado. Ainda é necessário adaptar os serviços de plataforma, renderer GS, áudio, controles, arquivos, memória executável e sincronização.

O alvo inicial deste repositório é `arm64-v8a`. A compatibilidade e o desempenho dos recompiladores de CPU precisam ser avaliados para ARM64; não se deve presumir que recompiladores x86-64 do desktop possam ser reutilizados sem adaptação. O caminho Vulkan do renderer GS também precisa ser validado no Android real.

Como referência de viabilidade, a documentação Libretro do core PCEE2 registra builds experimentais do núcleo PCSX2 para Android arm64-v8a. Isso não substitui o trabalho de uma aplicação Android independente: Droidsx2 não terá dependência de frontend Libretro.

## Estratégia de importação

1. Fixar uma revisão upstream por hash, em vez de acompanhar `master` sem controle.
2. Importar o código como componente upstream rastreável.
3. Preservar os avisos de copyright e a licença GPLv3+ do PCSX2.
4. Inventariar as dependências em `3rdparty` e as licenças individuais.
5. Isolar alterações específicas de Android em adaptadores e patches pequenos.
6. Manter a possibilidade de comparar e atualizar alterações com o upstream.

## Situação de licenças

O arquivo `LICENSE` que já existia neste repositório contém a GNU AGPL versão 3. O PCSX2 declara GPL versão 3 ou posterior. A integração ainda não foi feita; portanto, este repositório não deve sugerir que o núcleo upstream já foi incorporado. Antes de distribuir uma build derivada, será necessário preservar os textos aplicáveis, os avisos de autoria e as licenças de todas as dependências, e revisar os termos do conjunto.

Não remover nem substituir a licença upstream como parte de uma simples cópia de código.

## BIOS e jogos

Nenhuma BIOS, imagem de jogo ou outro conteúdo protegido será incluído no repositório ou no aplicativo. O fluxo final deve aceitar arquivos fornecidos pelo usuário e não oferecer downloads desses conteúdos.
