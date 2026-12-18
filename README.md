<p align="center"><img src="docs/imagens/logo.svg" width="96" alt=""></p>

<h1 align="center">mijia360-free</h1>

<p align="center">Firmware livre para a câmera Xiaomi Mijia 360° 720p (MJSXJ01CM). Roda do cartão microSD, com a nuvem desligada, vídeo RTSP e uma página de ajustes.</p>

<p align="center"><a href="../../releases/latest"><b>Baixar a versão mais recente</b></a>&nbsp;&nbsp;&nbsp;<a href="LEIA-ME.md">Guia de instalação</a>&nbsp;&nbsp;&nbsp;<a href="README.en.md">English</a></p>

![Página da câmera: Estado](docs/imagens/status.png)

Só para a MJSXJ01CM. Em outro modelo, inclusive as 360° de 1080p, não instale.

- **Instalar, atualizar e voltar ao firmware da Xiaomi:** [LEIA-ME.md](LEIA-ME.md)
- **Vídeo:** `rtsp://<endereço>/full`, 1280x720, sem som. Fica desligado até a senha ser criada.
- **Página de ajustes, com HTTPS:** direção da câmera, imagem, visão noturna, luz, Wi-Fi, rede, hora, gravação no cartão e aviso de movimento (ntfy e Home Assistant). Em português e inglês.
- **Montar a partir do código:** `scripts/build/` compila os programas, `scripts/montar-recovery.py` monta a imagem a partir do firmware original e `scripts/montar-zip.py` monta o pacote.

O firmware da Xiaomi não está neste repositório. Para relatar uma falha, veja [SECURITY.md](SECURITY.md).

## Telas

| Imagem | Wi-Fi | Sistema |
|---|---|---|
| ![Imagem](docs/imagens/imagem.png) | ![Wi-Fi](docs/imagens/wifi.png) | ![Sistema](docs/imagens/sistema.png) |

| Movimento | Gravação |
|---|---|
| ![Movimento](docs/imagens/movimento.png) | ![Gravação](docs/imagens/gravacao.png) |

<p align="center"><img src="docs/imagens/status-celular.png" width="260" alt="Página da câmera no celular"></p>

## Licença

MIT. As dos programas de outros autores estão em [licenses](licenses/README.md). Este projeto não é ligado à Xiaomi.
