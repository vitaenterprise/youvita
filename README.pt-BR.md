# YouVita

[English](README.md) · [Español](README.es.md) · **Português**

Um cliente não oficial do YouTube para PS Vita que parece parte do console. Sem conta do Google e sem servidor intermediário.

![YouVita na LiveArea](docs/media/livearea.jpg)

## O que faz

- Vídeo até **720p a 60 quadros por segundo**, decodificado pelo hardware do console.
- Início, busca com sugestões, canais, comentários, salvos e histórico.
- Inscrições guardadas no console. Podem ser importadas do Google Takeout ou do NewPipe.
- Legendas, velocidade e qualidade. Os vídeos continuam de onde você parou.
- Tudo funciona só com botões ou só com o toque.
- [Plugins](docs/plugins.pt-BR.md): cores, linhas do Início, idiomas e pequenos programas como o SponsorBlock.
- Português, inglês e espanhol.

| Início | Vídeo |
|---|---|
| ![Início](docs/media/home.jpg) | ![Vídeo](docs/media/player.jpg) |
| **Teclado** | **Ajustes** |
| ![Teclado](docs/media/keyboard.jpg) | ![Ajustes](docs/media/settings.jpg) |

## Instalar

É preciso um console com HENkaku ou Ensō.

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
