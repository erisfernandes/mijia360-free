# mijia360-free: instalação

Firmware livre para a câmera Xiaomi Mijia 360° 720p. O nosso programa roda do cartão de memória. Uma vez só, grava-se na câmera o firmware 3.3.6_2018120515 da Xiaomi com um pequeno arquivo nosso, que chama o programa do cartão. Sem o cartão, ela funciona como a de fábrica.

## Modelos compatíveis

| Etiqueta embaixo da câmera | Serve? |
|---|---|
| **MJSXJ01CM** (Mijia 360° 720p, com a base que gira) | Sim |
| Qualquer outra, inclusive as 360° de 1080p e a 720p sem a base que gira | **Não. Não instale** |

A imagem é feita para uma câmera só. Gravada em outro modelo, pode deixar a câmera sem ligar.

Testado em uma câmera, que veio com o firmware 3.3.6_2018062014. Com outras versões deve funcionar, mas ainda não foi testado.

## O que precisa

- Cartão microSD de até 32 GB.
- Rede Wi-Fi de 2,4 GHz, aberta ou com WPA.
- Um computador para preparar o cartão.

## Gravar o firmware (uma vez só)

**É o passo de risco:** se a energia cair durante a gravação, a câmera pode não ligar mais. Use tomada, não bateria
portátil.

1. **Formate o cartão em FAT32**, com uma partição só. Isso apaga o que houver nele.
2. Baixe o `mijia360-3.3.6_2018120515.zip`: https://mega.nz/file/YDR3mRbA#BMWEQyiokKKQoTMjh2mqAMI2G40tYMWpgA1SUzmCOdc
3. Descompacte e copie o `tf_recovery.img` para a raiz do cartão. Não mude o nome: a câmera só procura esse.
4. Confira no cartão, pelo PowerShell (troque `E:` pela letra dele):
   ```
   Get-FileHash E:\tf_recovery.img
   ```
   Tem que dar `9B9884A9839E78BCECDEA1B99A3A66C147D08192F712B5B3704DE48B043D7FA8`. Se for diferente, não use.
5. Com a câmera fora da tomada, ponha o cartão, ligue e espere 10 minutos sem tirar da tomada. A luz fica amarela
   durante a gravação. No fim, a câmera gira sozinha para se calibrar.

### O que há nesse arquivo, e como conferir

É o firmware da Xiaomi, sem mudança nenhuma, mais um arquivo: o `src/S99mijia360`, um texto curto que você pode ler neste
repositório. Ele só procura a pasta `mijia360` no cartão e inicia o programa. O firmware fica fora do GitHub porque é da
Xiaomi. Para não depender da nossa palavra, refaça a imagem (opcional, precisa do Python):

1. Baixe o original, do servidor da própria Xiaomi: https://cdn.cnbj2.fds.api.mi-img.com/chuangmi-cdn/product/ipc003/firmware/IPC003_3.3.6_2018120515.zip
2. Extraia o `tf_recovery.img` dele com o nome `original.img` e rode, na pasta deste repositório:
   ```
   python3 scripts/montar-recovery.py original.img tf_recovery.img
   ```
3. O SHA-256 que aparece tem que ser igual ao do passo 4 acima. Igual, o arquivo do Mega é exatamente esse.

## Instalar: o nosso programa

1. Grave o firmware (parte acima).
2. **Formate o cartão em FAT32**, com uma partição só. Isso apaga o que houver nele.
3. **Baixe** o `mijia360-free-X.Y.Z.zip`: https://github.com/erisfernandes/mijia360-free/releases/latest
4. **Extraia o zip e copie o que está dentro para a raiz do cartão.** O "Extrair tudo" do Windows cria uma pasta com o
   nome do zip: o que vai para o cartão é o conteúdo dela. Na raiz devem ficar o `wifi.txt` e a pasta `mijia360`.
5. **Configure o Wi-Fi:** abra o `wifi.txt` do cartão no Bloco de Notas e complete:
   ```
   SSID=nome da rede
   PASSWORD=senha da rede
   IP=
   ```
   A senha tem de 8 a 63 caracteres (vazia se a rede for aberta). O nome e a senha não podem ter `"` nem `\`.
   `IP=` é opcional: vazio, o roteador dá o endereço; com um endereço (por exemplo `IP=192.168.1.50`), a câmera usa
   esse, com o gateway e o DNS no `.1` da mesma rede. Salve.
6. **Ejete o cartão** pelo Windows, ponha na câmera e ligue na tomada.
7. **Espere cerca de 3 minutos.** A câmera liga, lê o `wifi.txt`, apaga o arquivo do cartão, reinicia e sobe o nosso programa.
8. **Ache o endereço:** tire a câmera da tomada e abra o `address.txt` na raiz do cartão. Ele traz o endereço da página
   ou o motivo de ela não ter conectado. Ponha o cartão de volta e ligue. O endereço também aparece na lista de
   aparelhos do roteador.
9. **Abra o endereço no navegador e crie o usuário e a senha.** Eles abrem a página e o vídeo, e até lá o vídeo fica
   desligado. Faça isso logo: quem abrir a página primeiro cria a senha.
   Com a senha criada, a câmera oferece o **HTTPS**, que cifra a conexão. Na primeira vez o navegador avisa "Não seguro", porque o
   certificado é da própria câmera: escolha Avançado e continue, ou instale o certificado (Sistema, Certificado HTTPS).
   Sem HTTPS, quem estiver na mesma rede pode ler o que passa. Dá para trocar depois em **Sistema**, **HTTPS**.

### Se o nosso programa não rodou

Se o `wifi.txt` continuar no cartão e não houver `address.txt`, o nosso programa não subiu. Confira se a pasta `mijia360`
está na raiz do cartão (não dentro de outra pasta) e se o firmware foi gravado: depois da gravação, o cartão usado nela
tem um `tf_recovery.img.bak`. Se mesmo assim não rodar, abra uma issue com a etiqueta da câmera.

## Atualizar

Em **Sistema**, **Atualizar**, **Escolher arquivo**, escolha o `mijia360-free-X.Y.Z.tar` da versão nova. A câmera
instala e reinicia. Os ajustes, a senha e o Wi-Fi continuam. Não precisa gravar a imagem de novo.

## Trocar o Wi-Fi

Pela página, em **Wi-Fi**. Se a câmera sumiu da rede, ou para usar uma rede aberta, crie um `wifi.txt` na raiz do
cartão com as três linhas do passo 5 e ligue a câmera com ele. `IP=` vazio volta para o endereço do roteador.

## Vídeo

`rtsp://<endereço>/full`: 1280x720, sem som, com o mesmo usuário e senha da página (VLC, Frigate, Home Assistant
e outros). Só por TCP; no VLC, se não abrir, ligue **RTP sobre RTSP (TCP)**.

## Aviso de movimento

Em **Movimento**, ligue **Detectar movimento**, escolha a sensibilidade e ponha em **Enviar para** o endereço de um
tópico do [ntfy](https://ntfy.sh) na rede de casa, por exemplo `http://192.168.1.20/camera`. A câmera não manda aviso
por HTTPS: use um ntfy instalado num computador da casa. Depois de um aviso, ela espera 1 minuto antes do próximo.

Para o Home Assistant, crie uma automação com o gatilho **Webhook**, marque o método GET e ponha o endereço dela em
**Home Assistant**, por exemplo `http://192.168.1.20:8123/api/webhook/camera-sala`.

## Gravação no cartão

Em **Gravação**, escolha **Sempre**, **Por horário** ou **Com movimento**. A câmera grava pedaços MP4 de 5 minutos, sem
som, na pasta `recordings` do cartão, e apaga os mais antigos conforme **Manter até** e **Deixar livre**. Um pedaço que
estava sendo gravado numa queda de energia se perde; os anteriores ficam.

## Voltar ao normal

Tire o cartão. Sem ele, a câmera roda só os programas da Xiaomi, inclusive a nuvem. Na memória fica um arquivo nosso,
que só procura o cartão na partida e, sem ele, não faz nada.

## Segurança e privacidade

- A câmera não fala com a nuvem da Xiaomi. Ela só usa a internet para acertar a hora, achar endereços (DNS) e mandar os
  avisos que você configurar.
- **Sem o cartão, esse bloqueio não existe.**
- O programa de vídeo da Xiaomi continua rodando na câmera: ele calibra o motor, cuida da visão noturna e escreve a
  data no vídeo.
- O nome e a senha do Wi-Fi ficam na memória da câmera. Se o `wifi.txt` tiver um erro, ele fica no cartão até você
  corrigir.
- O Linux da câmera é antigo (kernel 3.3) e não dá para trocar. Ponha a câmera numa rede separada e nunca abra porta
  dela para fora.
- SSH vem desligado. Em Sistema, defina a senha e ligue. Entre com `ssh root@<endereço>`.

## Problemas

- **Não achei a câmera:** leia o `address.txt` na raiz do cartão.
- **Endereço fixo errado e a câmera sumiu:** apague as linhas que começam com `NET_` no `mijia360/config.txt` do cartão.
- **Esqueci a senha:** apague as linhas `USER=` e `HA1=` do `mijia360/config.txt` do cartão. A página pede uma senha
  nova.
- **O vídeo não abre:** crie a senha na página e use-a no programa de vídeo.

## Licenças

MIT, no arquivo `LICENSE`. As dos programas de outros autores estão em `licenses/`. Este projeto não é ligado à Xiaomi.
