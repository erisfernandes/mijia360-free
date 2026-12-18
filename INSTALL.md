# mijia360-free: installation

Free firmware for the Xiaomi Mijia 360° 720p camera. Our software runs from the memory card. Once only, you write to the camera Xiaomi's firmware 3.3.6_2018120515 with one small file of ours, which starts the software on the card. Without the card, it works as the factory camera.

## Compatible models

| Label under the camera | Works? |
|---|---|
| **MJSXJ01CM** (Mijia 360° 720p, with the rotating base) | Yes |
| Any other, including the 1080p 360° ones and the 720p without the rotating base | **No. Do not install** |

The image is made for one camera only. Written to another model, it may leave the camera unable to start.

Tested on one camera, which came with firmware 3.3.6_2018062014. Other versions should work, but have not been tested yet.

## What you need

- A microSD card up to 32 GB.
- A 2.4 GHz Wi-Fi network, open or WPA.
- A computer to prepare the card.

## Write the firmware (once only)

**This is the risky step:** if power fails while it writes, the camera may not start again. Use a wall outlet, not a
power bank.

1. **Format the card as FAT32**, with a single partition. This erases what is on it.
2. Download `mijia360-3.3.6_2018120515.zip`: https://mega.nz/file/YDR3mRbA#BMWEQyiokKKQoTMjh2mqAMI2G40tYMWpgA1SUzmCOdc
3. Unzip it and copy `tf_recovery.img` to the root of the card. Do not rename it: the camera only looks for that name.
4. Check it on the card, in PowerShell (change `E:` to its letter):
   ```
   Get-FileHash E:\tf_recovery.img
   ```
   It must be `9B9884A9839E78BCECDEA1B99A3A66C147D08192F712B5B3704DE48B043D7FA8`. If it differs, do not use it.
5. With the camera unplugged, insert the card, plug it in and wait 10 minutes without unplugging. The light is yellow
   while it writes. At the end, the camera turns by itself to calibrate.

### What is in that file, and how to check it

It is Xiaomi's firmware, unchanged, plus one file: `src/S99mijia360`, a short text you can read in this repository. It
only looks for the `mijia360` folder on the card and starts the software. The firmware is not on GitHub because it
belongs to Xiaomi. You do not have to take our word for it: make the image yourself (optional, needs Python):

1. Download the original, from Xiaomi's own server: https://cdn.cnbj2.fds.api.mi-img.com/chuangmi-cdn/product/ipc003/firmware/IPC003_3.3.6_2018120515.zip
2. Extract its `tf_recovery.img` as `original.img` and run, in the folder of this repository:
   ```
   python3 scripts/montar-recovery.py original.img tf_recovery.img
   ```
3. The SHA-256 it prints must match the one in step 4 above. If it does, the file on Mega is exactly that one.

## Install: our software

1. Write the firmware (the part above).
2. **Format the card as FAT32**, with a single partition. This erases what is on it.
3. **Download** `mijia360-free-X.Y.Z.zip`: https://github.com/erisfernandes/mijia360-free/releases/latest
4. **Extract the zip and copy what is inside to the root of the card.** Windows "Extract all" creates a folder named
   after the zip: its contents go to the card. The root must hold `wifi.txt` and the `mijia360`
   folder.
5. **Set up the Wi-Fi:** open `wifi.txt` on the card in Notepad and fill in:
   ```
   SSID=network name
   PASSWORD=network password
   IP=
   ```
   The password has 8 to 63 characters (empty for an open network). The name and password cannot contain `"` or `\`.
   `IP=` is optional: empty, the router gives the address; with an address (for example `IP=192.168.1.50`), the camera
   uses it, with gateway and DNS at `.1` of the same network. Save.
6. **Eject the card** in Windows, put it in the camera and plug it in.
7. **Wait about 3 minutes.** The camera starts, reads `wifi.txt`, deletes the file from the card, restarts and brings up
   our software.
8. **Find the address:** unplug the camera and open `address.txt` in the root of the card. It holds the address of the
   page, or the reason the camera did not connect. Put the card back and plug it in. The address is also in the
   router's device list.
9. **Open the address in the browser and create the user and password.** They open the page and the video, and until
   then the video is off. Do it right away: whoever opens the page first creates the password.
   Once the password exists, the camera offers **HTTPS**, which encrypts the connection. The first time, the browser warns
   "Not secure", because the certificate is the camera's own: choose Advanced and continue, or install the certificate
   (System, HTTPS certificate). Without HTTPS, anyone on the same network can read what goes by. You can change it later in
   **System**, **HTTPS**.

### If our software did not run

If `wifi.txt` is still on the card and there is no `address.txt`, our software did not come up. Check that the `mijia360`
folder is in the root of the card (not inside another folder) and that the firmware was written: afterwards, the card used
for it holds a `tf_recovery.img.bak`. If it still does not run, open an issue with the label of the camera.

## Update

In **System**, **Update**, **Choose file**, pick the `mijia360-free-X.Y.Z.tar` of the new version. The camera installs it
and restarts. Settings, password and Wi-Fi are kept. There is no need to write the image again.

## Change the Wi-Fi

On the page, under **Wi-Fi**. If the camera is gone from the network, or to use an open network, create a `wifi.txt` in
the root of the card with the three lines of step 5 and start the camera with it. An empty `IP=` goes back to the
router's address.

## Video

`rtsp://<address>/full`: 1280x720, no sound, with the same user and password as the page (VLC, Frigate, Home
Assistant and others). TCP only; if VLC does not open it, turn on **RTP over RTSP (TCP)**.

## Motion notice

In **Motion**, turn on **Motion detection**, pick the sensitivity and put in **Send to** the address of an
[ntfy](https://ntfy.sh) topic on the home network, for example `http://192.168.1.20/camera`. The camera does not send
notices over HTTPS: use an ntfy installed on a computer at home. After a notice, it waits 1 minute before the next one.

For Home Assistant, create an automation with the **Webhook** trigger, allow the GET method and put its address in
**Home Assistant**, for example `http://192.168.1.20:8123/api/webhook/camera-room`.

## Recording to the card

In **Recording**, pick **Always**, **By schedule** or **On motion**. The camera writes 5-minute MP4 pieces, without sound,
to the card's `recordings` folder, and removes the oldest ones according to **Keep until** and **Leave free**. A piece
being written during a power cut is lost; the earlier ones stay.

## Back to normal

Take the card out. Without it, the camera runs only Xiaomi's programs, including the cloud. One file of ours stays in the
memory: it only looks for the card at start and, without it, does nothing.

## Security and privacy

- The camera does not reach Xiaomi's cloud. It only uses the internet to set the clock, look up addresses (DNS) and
  send the notices you set up.
- **Without the card, this block does not exist.**
- Xiaomi's video program keeps running in the camera: it calibrates the motor, handles night vision and writes the date
  on the video.
- The Wi-Fi name and password are kept in the camera's memory. If `wifi.txt` has a mistake, it stays on the card until
  you fix it.
- The camera's Linux is old (kernel 3.3) and cannot be replaced. Put the camera on a separate network and never forward
  a port of it to the outside.
- SSH comes turned off. In System, set the password and turn it on. Log in with `ssh root@<address>`.

## Problems

- **I cannot find the camera:** read `address.txt` in the root of the card.
- **Wrong fixed address and the camera is gone:** delete the lines starting with `NET_` in `mijia360/config.txt` on the card.
- **Forgot the password:** delete the `USER=` and `HA1=` lines in `mijia360/config.txt` on the card. The page asks for a
  new password.
- **The video does not open:** create the password on the page and use it in the video program.

## Licenses

MIT, in the `LICENSE` file. Those of programs by other authors are in `licenses/`. This project is not linked to Xiaomi.
