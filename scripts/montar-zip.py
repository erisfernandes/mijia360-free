"""Monta em dist/ o zip de instalacao (o conteudo vai para a raiz do cartao), o tar do botao Atualizar da pagina
e o zip do firmware para o Mega: o oficial 2018120515 da Xiaomi com o gancho que chama o start.sh do cartao.

Uso: py -3 -I scripts/montar-zip.py
Antes: scripts/build/*.sh, com as saidas em dist/bin/, e scripts/montar-recovery.py, com a saida em dist/tf_recovery.img.
"""
import hashlib
import io
import pathlib
import re
import sys
import tarfile
import zipfile

RAIZ = pathlib.Path(__file__).resolve().parent.parent
DIST = RAIZ / "dist"
VERSAO_FW = "3.3.6_2018120515"
FIRMWARE = "9b9884a9839e78bcecdea1b99a3a66c147d08192f712b5b3704de48b043d7fa8"  # SHA-256 do dist/tf_recovery.img
BIN = ["camwatch", "dropbearmulti", "motor", "sink", "tlsd", "video"]
SRC = ["start.sh", "md.sh", "rec.sh", "httpd.conf", "uninstall.sh"]
DATA = (2026, 12, 17, 0, 0, 0)  # fixa: o mesmo conteudo da sempre o mesmo SHA-256
GUIAS = ["LEIA-ME.md", "INSTALL.md", "LICENSE"]


def main():
    versao = re.search(r"const VERSION = '([\d.]+)'", (RAIZ / "www/app.js").read_text("utf-8")).group(1)
    itens = {f"mijia360/{n}": RAIZ / "src" / n for n in SRC}
    itens.update({f"mijia360/bin/{n}": DIST / "bin" / n for n in BIN})
    itens.update({f"mijia360/licenses/{n}": RAIZ / "licenses" / n for n in ("README.md", "dropbear.txt", "mbedtls.txt", "uclibc-ng.txt")})
    itens.update({f"mijia360/{n}": RAIZ / n for n in GUIAS})
    itens.update({f"mijia360/{p.relative_to(RAIZ).as_posix()}": p for p in (RAIZ / "www").rglob("*") if p.is_file()})
    faltam = [str(p) for p in itens.values() if not p.is_file()]
    if faltam:
        sys.exit("Falta: " + ", ".join(faltam))
    dados = {nome: p.read_bytes() for nome, p in itens.items()}
    dados["wifi.txt"] = b"SSID=\r\nPASSWORD=\r\nIP=\r\n"

    firmware = (DIST / "tf_recovery.img").read_bytes()
    if hashlib.sha256(firmware).hexdigest() != FIRMWARE:
        sys.exit("dist/tf_recovery.img diferente do conferido: refaca com o montar-recovery.py")
    teste = ""
    for nome in ("LEIA-ME.md", "INSTALL.md"):
        guia = dados[f"mijia360/{nome}"].decode("utf-8")
        if FIRMWARE.upper() not in guia or VERSAO_FW not in guia:
            sys.exit(f"{nome}: o codigo ou a versao do firmware no guia esta velho")
        if "LINK-MEGA" in guia or "LINK-GITHUB" in guia:
            print(f"AVISO: {nome} ainda sem algum link (Mega ou GitHub). Nao publicar.")
            teste = "-teste"   # sem os links, o nome avisa que nao e para publicar
    for nome, d in dados.items():
        if d[:2] == b"#!" and b"\r" in d:
            sys.exit(f"{nome} com fim de linha do Windows: nao roda na camera")
    usados = set()
    for nome in ("start.sh", "www/cgi-bin/api"):
        usados |= set(re.findall(r"\$XF/(bin/[\w.]+|\w+\.(?:sh|conf))", dados[f"mijia360/{nome}"].decode("utf-8")))
    sem = sorted(u for u in usados if f"mijia360/{u}" not in dados)
    if sem:
        sys.exit("Os scripts usam e nao esta no pacote: " + ", ".join(sem))

    base = DIST / f"mijia360-free-{versao}{teste}"
    with zipfile.ZipFile(f"{base}.zip", "w", zipfile.ZIP_DEFLATED) as z:
        for nome in sorted(dados):
            z.writestr(zipfile.ZipInfo(nome, DATA), dados[nome], zipfile.ZIP_DEFLATED)
    with tarfile.open(f"{base}.tar", "w", format=tarfile.USTAR_FORMAT) as t:
        for nome in sorted(n for n in dados if n.startswith("mijia360/")):
            info = tarfile.TarInfo(nome)
            info.size, info.mode = len(dados[nome]), 0o755
            t.addfile(info, io.BytesIO(dados[nome]))
    volta = DIST / f"mijia360-{VERSAO_FW}.zip"   # para o Mega: o tf_recovery.img ja com o nome certo
    with zipfile.ZipFile(volta, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr(zipfile.ZipInfo("tf_recovery.img", DATA), firmware, zipfile.ZIP_DEFLATED)
    for p in (pathlib.Path(f"{base}.zip"), pathlib.Path(f"{base}.tar"), volta):
        print(f"{p.name}: {p.stat().st_size} bytes, SHA-256 {hashlib.sha256(p.read_bytes()).hexdigest()}")


if __name__ == "__main__":
    main()
