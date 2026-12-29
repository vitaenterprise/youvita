# Como colaborar

[English](CONTRIBUTING.md) · [Español](CONTRIBUTING.es.md) · **Português**

Você pode testar em outros consoles (PS TV, modelos japoneses, PS Vita 1000), [relatar problemas](https://github.com/vitaentrerprise/youvita/issues), escrever ou traduzir
[plugins](docs/plugins.pt-BR.md), ou enviar código. Para mudanças grandes, abra antes uma issue.

## Onde está cada coisa

| Caminho | O que é |
|---|---|
| `src/` | O app. `app.*`: laço principal; `principal.cpp`: quase todas as telas; `ver.cpp`: reprodutor; `idioma.cpp`: textos |
| `src/plugins.*`, `src/guion.*`, `src/guiones.*` | Plugins e seu JavaScript isolado |
| `motor/` | Motor de vídeo e dados, baseado no VivoTube. `core/` também roda no PC; `vita/` precisa do console |
| `tests/`, `motor/tests/` | Testes no PC: `sh tests/run.sh` |
| `ejemplos/plugins/` | Plugins de exemplo |

Se a ligação falhar com "segment 1 overlaps", mude `YV_RELLENO` como explica o `CMakeLists.txt`.

## Regras

1. **Nunca bloqueie a thread principal**, a que desenha. Rede, arquivos, JSON e imagens vão para `aparte()` ou `jobs`.
2. **720p60 precisa ser fluido:** 59,8 quadros por segundo ou mais e no máximo 1 perdido a cada 10 s (linhas `stats:` do `log.txt`).
3. **Teste o vídeo em um console real.** Compilar não basta.
4. **Tudo funciona só com botões e só com o toque.**
5. **Todo texto visível usa `tr("…")`** e tem sua linha em `src/idioma.cpp`, nos três idiomas.
6. **Nada de arquivos da Sony, chaves ou dados pessoais.** Código copiado deve ser compatível com MIT e constar em `assets/licencias.txt`.

Um pull request aceito pode entrar como um commit novo que cita você. As contribuições usam a [licença MIT](LICENSE).
