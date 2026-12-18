<p align="center"><img src="docs/imagens/logo.svg" width="96" alt=""></p>

<h1 align="center">mijia360-free</h1>

<p align="center">Free firmware for the Xiaomi Mijia 360° 720p camera (MJSXJ01CM). Runs from the microSD card, with the cloud turned off, RTSP video and a settings page.</p>

<p align="center"><a href="../../releases/latest"><b>Download the latest version</b></a>&nbsp;&nbsp;&nbsp;<a href="INSTALL.md">Installation guide</a>&nbsp;&nbsp;&nbsp;<a href="README.md">Português</a></p>

![Camera page: Status](docs/imagens/status-en.png)

Only for the MJSXJ01CM. Do not install it on another model, including the 1080p 360° ones.

- **Install, update and go back to Xiaomi's firmware:** [INSTALL.md](INSTALL.md)
- **Video:** `rtsp://<address>/full`, 1280x720, no sound. Off until the password is created.
- **Settings page, with HTTPS:** camera direction, image, night vision, light, Wi-Fi, network, time, recording to the card and motion notice (ntfy and Home Assistant). In Portuguese and English.
- **Build from source:** `scripts/build/` compiles the programs, `scripts/montar-recovery.py` makes the image from the original firmware and `scripts/montar-zip.py` makes the package.

Xiaomi's firmware is not in this repository. To report a flaw, see [SECURITY.md](SECURITY.md).

## Screens

| Image | Wi-Fi | System |
|---|---|---|
| ![Image](docs/imagens/imagem-en.png) | ![Wi-Fi](docs/imagens/wifi-en.png) | ![System](docs/imagens/sistema-en.png) |

| Motion | Recording |
|---|---|
| ![Motion](docs/imagens/movimento-en.png) | ![Recording](docs/imagens/gravacao-en.png) |

<p align="center"><img src="docs/imagens/status-celular-en.png" width="260" alt="Camera page on the phone"></p>

## License

MIT. Those of programs by other authors are in [licenses](licenses/README.md). This project is not linked to Xiaomi.
