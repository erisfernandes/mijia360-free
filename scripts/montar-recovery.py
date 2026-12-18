#!/usr/bin/env python3
"""Monta a nossa tf_recovery.img: o firmware oficial da Xiaomi mais um arquivo nosso, o gancho S99mijia360.

    montar-recovery.py oficial-tf_recovery.img saida/tf_recovery.img

Kernel, sistema e os arquivos da Xiaomi ficam byte a byte iguais. O gancho entra num bloco livre da particao de
dados (JFFS2 so acrescenta nos: nada e reescrito) e, na partida, sobe o mijia360/start.sh do cartao. Sem o cartao,
a camera e a de fabrica. A imagem oficial e da Xiaomi: nem ela nem a saida vao para o repositorio publico.
"""
import hashlib, struct, sys, zlib
from pathlib import Path

# IPC003_3.3.6_2018120515 (MJSXJ01CM), o firmware testado na camera. Outra versao: conferir antes de trocar aqui.
OFICIAL = "1de886c1883cb7d09b1ca8cbd09cd8907fb71bd7f04325516b2245ba440a9075"
DADOS, FIM = 0xca0000, 0xf80000  # o U-Boot grava exatamente 0xf80000 bytes a partir de 0x60000; CONFIG e FACTORY ficam
BLOCO = 0x10000
PASTA, NOME = ("imi", "imi_init"), "S99mijia360"
GANCHO = Path(__file__).resolve().parent.parent / "src" / NOME
DIRENT, INODE, LIMPO = 0xe001, 0xe002, 0x2003
F_INODE = "<IIIHHIIIIIIIBBH"


def crc(b):  # CRC32 comecando de 0 e sem inversao no fim: o do JFFS2 e o do rodape da imagem
    return zlib.crc32(b, 0xffffffff) ^ 0xffffffff


def no(tipo, corpo, fim):
    """corpo: campos ate os CRCs; fim: o que vem depois deles (nome ou dados)."""
    cab = struct.pack("<HHI", 0x1985, tipo, 12 + len(corpo) + 8 + len(fim))
    cab += struct.pack("<I", crc(cab)) + corpo
    a, b = (crc(cab), crc(fim)) if tipo == DIRENT else (crc(fim), crc(cab))
    n = cab + struct.pack("<II", a, b) + fim
    return n + b"\xff" * (-len(n) % 4)


def no_dirent(pai, versao, ino, hora, nome):
    return no(DIRENT, struct.pack("<IIIIBBH", pai, versao, ino, hora, len(nome), 8, 0), nome)  # 8: arquivo comum


def no_arquivo(ino, modo, dono, hora, dados, z=None):
    assert 0 < len(dados) <= 4096, "um no JFFS2 leva no maximo uma pagina"
    z = z or zlib.compress(dados, 9)
    return no(INODE, struct.pack(F_INODE, ino, 1, modo, *dono, len(dados), hora, hora, hora, 0, len(z), len(dados),
                                 6, 0, 0), z)


def ler(d):
    """Nos da particao: ({(pai, nome): (versao, ino, posicao)}, {ino: [(campos, posicao)]})."""
    nomes, inodes, p = {}, {}, 0
    while p + 12 <= len(d):
        magico, tipo, tam, c = struct.unpack_from("<HHII", d, p)
        if magico != 0x1985 or crc(d[p:p + 8]) != c:
            p += 4
            continue
        if tipo == DIRENT:
            pai, versao, ino, _, n = struct.unpack_from("<IIIIB", d, p + 12)
            chave = pai, d[p + 40:p + 40 + n].decode()
            if chave not in nomes or versao > nomes[chave][0]:
                nomes[chave] = versao, ino, p
        elif tipo == INODE:
            campos = struct.unpack_from(F_INODE, d, p + 12)
            inodes.setdefault(campos[0], []).append((campos, p))
        p += tam + 3 & ~3
    return nomes, inodes


def pasta(nomes, caminho):
    ino = 1
    for parte in caminho:
        ino = nomes[ino, parte][1]
    return ino


def conferir_formato(d, nomes, inodes, pai):
    """Refaz um arquivo da propria Xiaomi com o nosso codigo: tem que sair byte a byte igual."""
    nome = "S99zerlot"
    versao, ino, p = nomes[pai, nome]
    (c, q), = inodes[ino]
    z = d[q + 68:q + 68 + c[10]]  # o zlib da Xiaomi comprime diferente: reusa os dados e compara o resto
    arquivo = no_arquivo(ino, c[2], c[3:5], c[6], zlib.decompress(z), z)
    for feito, pos in (no_dirent(pai, versao, ino, c[6], nome.encode()), p), (arquivo, q):
        assert d[pos:pos + len(feito)] == feito, "o formato dos nos nao bate com o da imagem oficial"


def montar(img, gancho):
    if hashlib.sha256(img).hexdigest() != OFICIAL:
        raise SystemExit("A imagem de entrada nao e a oficial IPC003_3.3.6_2018120515 (SHA-256 diferente).")
    if b"\r" in gancho or not gancho.startswith(b"#!/bin/sh\n"):
        raise SystemExit("O gancho precisa ser um script com fim de linha do Linux.")
    assert struct.pack("<I", crc(img[:FIM])) == img[FIM:]
    d = img[DADOS:FIM]
    nomes, inodes = ler(d)
    pai = pasta(nomes, PASTA)
    conferir_formato(d, nomes, inodes, pai)
    assert (pai, NOME) not in nomes
    ino = max(*inodes, *(v[1] for v in nomes.values())) + 1
    versao = max(v[0] for (p, _), v in nomes.items() if p == pai) + 1
    (c, _), = inodes[nomes[pai, "S99zerlot"][1]]  # mesmo modo, dono e data dos vizinhos
    novo = d[:12] + no_arquivo(ino, c[2], c[3:5], c[6], gancho) + no_dirent(pai, versao, ino, c[6], NOME.encode())
    assert struct.unpack_from("<HH", novo) == (0x1985, LIMPO)  # marca de bloco apagado, copiada do primeiro bloco
    livre = next(b for b in range(0, len(d), BLOCO) if d[b:] == b"\xff" * (len(d) - b))
    assert len(novo) <= BLOCO
    d = d[:livre] + novo + d[livre + len(novo):]

    # confere lendo de volta
    n2, i2 = ler(d)
    assert n2.pop((pai, NOME))[1] == ino and n2 == nomes
    (c, q), = i2.pop(ino)
    assert i2 == inodes and zlib.decompress(d[q + 68:q + 68 + c[10]]) == gancho
    s = img[:DADOS] + d
    a = DADOS + livre
    assert s[:a] == img[:a] and s[a + len(novo):] == img[a + len(novo):FIM]
    return s + struct.pack("<I", crc(s)), a, len(novo)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    saida = Path(sys.argv[2])
    img, onde, quanto = montar(Path(sys.argv[1]).read_bytes(), GANCHO.read_bytes())
    saida.parent.mkdir(parents=True, exist_ok=True)
    saida.write_bytes(img)
    print(f"{saida}: {len(img)} bytes, {quanto} bytes nossos em 0x{onde:x}\nSHA-256 {hashlib.sha256(img).hexdigest()}")
