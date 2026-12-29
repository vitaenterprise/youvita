# Plugins

[English](plugins.md) · [Español](plugins.es.md) · **Português**

Um plugin é uma pasta, `ux0:data/youvita/plugins/<id>/`, com um `plugin.json` e, se tiver código, um `main.js`. O `id` é o nome
da pasta: letras, números, `-` e `_`. Copie, abra o app e ative em Ajustes → Plugins. Se um estragar o app, segure **L** ao
abrir para iniciar sem plugins. Exemplos: [`ejemplos/plugins`](../ejemplos/plugins).

## `plugin.json`

| Campo | Conteúdo |
|---|---|
| `api` | `1`. Obrigatório |
| `nombre`, `version`, `autor` | Textos curtos: nome, versão, autor |
| `colores` | `[{"nombre", "color": "#RRGGBB"}]`, até 24. São escurecidas até o texto ficar legível |
| `filas` | Linhas do Início: `[{"nombre", "buscar"}]` (uma busca) ou `[{"nombre", "canal": "UC…"}]`, até 4 |
| `idioma` | Um idioma: `{"nombre", "youtube": "fr", "textos": {"Buscar": "Rechercher"}}`. O que faltar aparece em inglês |
| `clientes` | Perfis de cliente do YouTube, no formato de `motor/assets/clients.json`. Se estiver errado, não há vídeo |
| `permisos` | Só com `main.js`: lista de `red`, `saltar`, `filtrar`, `menu` |
| `dominios` | Só com `red`: até 5 nomes exatos de servidor |

Para traduzir o app, isto cria um modelo com todos os textos:

```bash
python3 tools/plantilla_idioma.py "Français" fr > plugin.json
```

Cada arquivo pode ter 256 KB e até 32 plugins são lidos. Um mal escrito é rejeitado inteiro, e Ajustes diz por quê.

## `main.js` (API 1, pode mudar)

O app chama estas funções se existirem e tiverem permissão. `video` é `{id, titulo, canal, canalId, duracion}`.

| Função | Permissão | Devolve |
|---|---|---|
| `alAbrirVideo(video)` | `saltar` | `[{desde, hasta, nombre}]`: segundos a pular, uma vez cada |
| `filtrarLista(videos)` | `filtrar` | Os `id` a tirar da lista |
| `menuOpciones(video)` | `menu` | `[{nombre, accion}]`, até 4 opções |
| `alElegir(accion, video)` | `menu` | `{aviso, buscar}`: mostrar um aviso ou iniciar uma busca |

O objeto global `youvita` tem `api`, `idioma`, `pide(url)` → `{estado, texto}` (`estado` é 0 sem resposta), `sha256(texto)` e
`anota(texto)`, que escreve no registro. Tudo é síncrono: não há `fetch`, arquivos, temporizadores nem promessas.

## Limites

- 8 MB de memória, 0,5 s de cálculo por chamada e 256 KB por resultado.
- 4 pedidos por chamada, de 10 s e 512 KB cada. Só HTTPS para os servidores declarados, sem redirecionamentos nem cookies.
- O código roda em sua própria thread e o app nunca espera por ele.
- As permissões são mostradas antes de ativar, e de novo se uma versão nova pedir outras.
- Três falhas seguidas o desativam.

O exemplo do SponsorBlock só envia os 4 primeiros caracteres do SHA-256 do vídeo. Os dados são de
[sponsor.ajay.app](https://sponsor.ajay.app), CC BY-NC-SA 4.0: é preciso citar e não valem para uso comercial.
