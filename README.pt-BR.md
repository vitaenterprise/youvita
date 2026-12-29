<div align="center">

<h1><img src="docs/media/logo.png" alt="YouVita" width="560"></h1>

**Seu YouTube, em casa no PS Vita. 720p60, botões ou toque, sem conta do Google.**

[![CI](https://img.shields.io/github/actions/workflow/status/vitaenterprise/youvita/ci.yml?branch=main&label=CI)](https://github.com/vitaenterprise/youvita/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/vitaenterprise/youvita?include_prereleases)](https://github.com/vitaenterprise/youvita/releases)
[![Downloads](https://img.shields.io/github/downloads/vitaenterprise/youvita/total)](https://github.com/vitaenterprise/youvita/releases)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![PS Vita](https://img.shields.io/badge/PS%20Vita-HENkaku%20%7C%20Ens%C5%8D-1159B8)](#instalar)

[English](README.md) · [Español](README.es.md) · Português

<img src="docs/media/hero.jpg" alt="YouVita em um console portátil, com sua tela de Início" width="800">

[**Baixar o VPK**](https://github.com/vitaenterprise/youvita/releases/latest) · [Instalar](#instalar) · [Controles](#controles) · [Plugins](docs/plugins.pt-BR.md) · [Colaborar](CONTRIBUTING.pt-BR.md)

</div>

Um cliente não oficial do YouTube feito para o console: parece parte do sistema, aproveita todos os botões e decodifica o
vídeo com o próprio hardware. Fala direto com o YouTube, sem servidor intermediário.

> **Estado:** estável em um **PS Vita 2000 com firmware 3.60**. Falta testar em PS TV e outros modelos:
> [conte para nós](https://github.com/vitaenterprise/youvita/issues).

## O que faz

- **720p a 60 quadros por segundo**, decodificado pelo hardware do console.
- **Botões ou toque**: tudo funciona só com um dos dois.
- **A lista continua com você**: veja um vídeo ao lado da lista de onde ele saiu, ou em tela cheia.
- **Busca** com teclado próprio e sugestões enquanto você digita.
- **Inscrições sem conta**, guardadas no console. Podem ser importadas do Google Takeout ou do NewPipe.
- **Continue de onde parou**: histórico, salvos e continuar, também pela LiveArea.
- **Legendas, velocidade, qualidade e comentários.**
- **[Plugins](docs/plugins.pt-BR.md)**: cores, linhas do Início, idiomas e pequenos programas como o SponsorBlock.
- **Privado**: sem telemetria; seus dados ficam no cartão de memória.
- **Português, inglês e espanhol.**

| Vídeo | LiveArea |
|---|---|
| ![Vídeo](docs/media/player.jpg) | ![LiveArea](docs/media/livearea.jpg) |
| **Teclado** | **Ajustes** |
| ![Teclado](docs/media/keyboard.jpg) | ![Ajustes](docs/media/settings.jpg) |

## Instalar

É preciso um console com HENkaku ou Ensō e ativar **Enable Unsafe Homebrew** em HENkaku Settings.

1. Baixe o VPK em [Releases](https://github.com/vitaenterprise/youvita/releases).
2. Copie para o console e abra com o VitaShell.

Para atualizar, instale a versão nova por cima. O histórico, os salvos e os ajustes são mantidos.

**Testado em** um PS Vita 2000 com firmware 3.60. Não testado em PS TV nem em consoles japoneses (○ e ✕ trocados):
[conte para nós se testar](https://github.com/vitaenterprise/youvita/issues).

## Controles

| Para | Aperte |
|---|---|
| Mudar de seção | L e R |
| Ver um vídeo | ✕, e ✕ de novo para tela cheia |
| Buscar | △ |
| Opções de um vídeo | □ |
| Pular 10 s em tela cheia | L e R |
| Pausar | START |
| Voltar | ○ |

O rodapé da tela sempre mostra o que cada botão faz.

## Importar inscrições

1. Exporte do [Google Takeout](https://takeout.google.com) (só YouTube → inscrições, um CSV) ou do NewPipe (JSON).
2. Copie o arquivo para `ux0:data/youvita/`, com "inscrições" no nome.
3. Abra Ajustes → Importar inscrições.

## Limites

- Sem transmissões ao vivo, sem Shorts e sem login no Google.
- O YouTube muda sua API interna sem avisar: os vídeos podem parar de funcionar até sair uma atualização.

## Se algo der errado

| Acontece isto | Tente |
|---|---|
| "Sem conexão" com o Wi‑Fi ligado | Aperte o botão PS e volte |
| Nada carrega e fala da data | Acerte a data e a hora do console |
| Um plugin estraga o app | Segure L ao abrir para iniciar sem plugins |
| Fecha sozinho | Copie `ux0:data/youvita/log.txt` antes de abrir de novo e [avise aqui](https://github.com/vitaenterprise/youvita/issues) |

## Privacidade

Histórico, salvos, inscrições e ajustes ficam em `ux0:data/youvita/`. Não há telemetria. O app fala com o YouTube, e com outros
sites só se você ativar um plugin que diga isso. O registro não guarda títulos, canais nem
buscas, mas guarda os identificadores dos vídeos abertos: confira antes de compartilhar.

## Compilar

```bash
git clone https://github.com/vitaenterprise/youvita.git && cd youvita
tools/setup-vitasdk.sh "$HOME/vitasdk"      # só uma vez; Linux
export VITASDK="$HOME/vitasdk" PATH="$HOME/vitasdk/bin:$PATH"
cmake -S . -B build && make -C build        # build/youvita.vpk
sh tests/run.sh                             # testes no PC
```

Para colaborar: [CONTRIBUTING.pt-BR.md](CONTRIBUTING.pt-BR.md).

## Créditos e licença

[MIT](LICENSE). O motor de vídeo e dados vem do [VivoTube](https://github.com/hamburger101/VivoTube) (MIT). Outros componentes:
[NOTICE](NOTICE). Sem relação com Google, YouTube ou Sony.
