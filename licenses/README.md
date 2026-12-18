# Licenses

mijia360-free is under the MIT license (`LICENSE`). Its programs carry parts of other projects:

| Project | Used in | License | Text | Source |
|---|---|---|---|---|
| Dropbear 2025.88 | `bin/dropbearmulti` (SSH) | MIT and similar | `dropbear.txt` | https://matt.ucc.asn.au/dropbear/ |
| Mbed TLS 3.6.2 | `bin/tlsd` (HTTPS) | Apache-2.0 | `mbedtls.txt` | https://github.com/Mbed-TLS/mbedtls |
| uClibc-ng 1.0.50 | all of `bin/` except `video` | LGPL-2.1 or later | `uclibc-ng.txt` | https://uclibc-ng.org |

Dropbear is built with replacements for a few system calls the camera's old kernel lacks (`src/dropbear/`). They and the
way to build each program, also with another version of these libraries, are in `scripts/build/` of the repository.

`tf_recovery.img` is Xiaomi's own firmware 3.3.6_2018120515 for this camera with one file of ours added. It is not under
the MIT license: it belongs to Xiaomi and to the authors of the free software inside it (Linux, BusyBox and others).
This project is not linked to Xiaomi.
