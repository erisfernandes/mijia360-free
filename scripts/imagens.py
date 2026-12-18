"""Gera docs/imagens/ para o GitHub: telas da pagina (pt e en), logo e previa social. Dados inventados, sem camera.
Uso, no Debian do WSL: /opt/pw/bin/python scripts/imagens.py"""
import json, mimetypes, os, pathlib, shutil
from playwright.sync_api import sync_playwright

RAIZ = pathlib.Path(__file__).resolve().parent.parent
WWW, SAIDA = RAIZ / "www", RAIZ / "docs/imagens"
PAGINAS = {"status": "status", "image": "imagem", "motion": "movimento", "recording": "gravacao", "wifi": "wifi", "system": "sistema"}


def estado(en):
    return {"auth": True, "version": "0.1.3", "user": "user" if en else "usuario", "name": "living-room" if en else "camera-sala",
            "video": True, "ir": "day", "led": "blue", "ip": "192.168.0.50", "ssid": "Home" if en else "Casa", "signal": "70",
            "time": "2026-12-17 10:15", "uptime": 5400, "card_total": 15558144, "card_used": 1048576, "kernel": "3.3.0",
            "mem_total": 61292, "mem_used": 40800, "md_last": "2026-12-17 09:48", "ssh_pass": False,
            "model": "chuangmi.camera.v2", "stock": "3.3.6_2018120515", "ptz": "h=27 v=7", "calib": False,
            "cfg": {"IR_MODE": "auto", "LED_MODE": "auto", "BRIGHTNESS": "128", "CONTRAST": "128", "SATURATION": "128",
                    "SHARPNESS": "128", "MIRROR": "0", "FLIP": "0", "OSD": "1", "TZ": "<-03>3", "NET_MODE": "dhcp", "SSH": "0",
                    "CLOUD": "0", "HOSTNAME": "living-room" if en else "camera-sala", "MD": "1", "MD_LEVEL": "medium",
                    "MD_URL": "http://192.168.0.20/camera", "MD_HA": "http://192.168.0.20:8123/api/webhook/camera", "REC": "motion", "REC_DAYS": "7", "REC_FREE": "10"}}


def atender(en):
    def rota(r):
        u = r.request.url.split("/", 3)[3]
        if u.startswith("cgi-bin/api"):
            acao = u.partition("?")[2].split("&")[0]
            j = {"recs": {"free": 12582912, "recs": [{"n": "2026-12-17_09-48-00.mp4", "s": 23592960},
                                                     {"n": "2026-12-17_08-30-00.mp4", "s": 21495808}]},
                 "log": {"log": "2026-12-17 08:45:10 clock synced\n"}}.get(acao, estado(en))
            return r.fulfill(status=200, content_type="application/json", body=json.dumps(j))
        p = WWW / (u.partition("?")[0] or "index.html")
        if not p.is_file():
            return r.fulfill(status=404)
        r.fulfill(status=200, content_type=mimetypes.guess_type(p.name)[0] or "text/plain", body=p.read_bytes())
    return rota


SAIDA.mkdir(parents=True, exist_ok=True)
shutil.copy(WWW / "logo.svg", SAIDA / "logo.svg")
with sync_playwright() as pw:
    for en in (False, True):
        idioma = "en_US" if en else "pt_BR"   # o campo de data segue o idioma do navegador, nao o da pagina
        nav = pw.chromium.launch(args=[f"--lang={idioma.replace('_', '-')}"], env={**os.environ, "LANGUAGE": idioma})
        fim = "-en" if en else ""
        for celular in (False, True):
            ctx = nav.new_context(locale="en-US" if en else "pt-BR", device_scale_factor=2 if celular else 1,
                                  viewport={"width": 390, "height": 844} if celular else {"width": 1280, "height": 830})
            pg = ctx.new_page()
            erros = []
            pg.on("pageerror", lambda e: erros.append(str(e)))
            pg.route("**/*", atender(en))
            pg.goto("http://192.168.0.50/")
            pg.wait_for_selector("#p-status.on")
            for alvo, nome in ({"status": "status-celular"} if celular else PAGINAS).items():
                if not celular:
                    pg.click(f'.cat[data-p="{alvo}"]')
                pg.mouse.move(700, 790)
                pg.wait_for_timeout(700)
                largo = pg.evaluate("document.documentElement.scrollWidth - innerWidth")
                assert largo <= 0 and not erros, (nome, largo, erros)
                pg.screenshot(path=str(SAIDA / f"{nome}{fim}.png"))
            ctx.close()
        nav.close()
    nav = pw.chromium.launch()
    pg = nav.new_page(viewport={"width": 1280, "height": 640})
    pg.set_content(f"""<style>body{{margin:0;background:#0b0d11;height:640px;display:flex;align-items:center;gap:74px;padding-left:98px;
      font-family:"Segoe UI Variable","Segoe UI",system-ui,sans-serif}} svg{{width:256px;flex:none}}
      h1{{margin:0 0 18px;font-size:80px;font-weight:600;color:#eef1f5;line-height:1.1}} p{{margin:0;font-size:34px;line-height:46px;color:#a9b1bd;max-width:720px}}</style>
      {(WWW / "logo.svg").read_text()}<div><h1>mijia360-free</h1><p>Free firmware for the<br>Xiaomi Mijia 360° 720p camera</p></div>""")
    pg.screenshot(path=str(SAIDA / "previa-social.png"))
    nav.close()
print(*sorted(p.name for p in SAIDA.iterdir()))
