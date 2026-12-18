# Preparação do núcleo ARMSX2

A revisão fixada do ARMSX2 inclui o código do Shaderc, mas não inclui os repositórios Git de suas dependências em `shaderc/third_party`. A configuração CMake Android requer, no mínimo, glslang, SPIRV-Tools e SPIRV-Headers.

O script `tools/prepare_armsx2.py`:

1. Inicializa o submódulo ARMSX2 na revisão registrada pelo Droidsx2.
2. Executa o `utils/git-sync-deps` do Shaderc, que lê o arquivo `DEPS` e baixa as revisões exatas declaradas nele.
3. Verifica os hashes de glslang, SPIRV-Tools e SPIRV-Headers antes de liberar o passo de compilação.

Execute na raiz do repositório:

```bash
python tools/prepare_armsx2.py
./gradlew -Pdroidsx2.useArmsx2Core=true :app:assembleDebug
```

No Windows, use `py -3 tools/prepare_armsx2.py` caso `python` não aponte para Python 3.

O Gradle falha cedo com uma mensagem explícita caso o modo ARMSX2 seja ativado sem essas fontes. O build padrão continua usando o JNI de diagnóstico e não baixa dependências.

## Observação

A preparação depende de Git, Python 3 e acesso à rede para clonar os repositórios upstream. O submódulo mantém a revisão do emulador fixada; os diretórios `third_party` do Shaderc são dependências ignoradas pelo próprio projeto Shaderc e não alteram o commit do submódulo.
