'use strict';
/* mijia360-free settings page. Talks to cgi-bin/api. The password never travels in clear:
   the page sends md5(user:mijia360-free:password) once when it is set, and a one-time proof to sign in. */

const VERSION = '1.0.0';
// a page kept by the browser from an older version with this newer code: fetch the page again, once (13/12/2026)
if (document.querySelector('meta[name="xf-v"]')?.content !== '?v=' + VERSION && location.search !== '?v=' + VERSION) location.replace('?v=' + VERSION);
const REALM = 'mijia360-free';

// ---------- MD5 (RFC 1321) ----------
function md5b(b) { // bytes in, 16 bytes out
  const n = ((b.length + 8 >> 6) + 1) * 16, w = new Array(n).fill(0);
  for (let i = 0; i < b.length; i++) w[i >> 2] |= b[i] << (i % 4 * 8);
  w[b.length >> 2] |= 0x80 << (b.length % 4 * 8); w[n - 2] = b.length * 8;
  const K = [], S = [7,12,17,22,5,9,14,20,4,11,16,23,6,10,15,21];
  for (let i = 0; i < 64; i++) K[i] = Math.floor(Math.abs(Math.sin(i + 1)) * 2 ** 32) | 0;
  let [a0, b0, c0, d0] = [0x67452301, 0xefcdab89 | 0, 0x98badcfe | 0, 0x10325476];
  for (let j = 0; j < n; j += 16) {
    let [a, b1, c, d] = [a0, b0, c0, d0];
    for (let i = 0; i < 64; i++) {
      let f, g, r = i >> 4;
      if (r === 0) { f = (b1 & c) | (~b1 & d); g = i; }
      else if (r === 1) { f = (d & b1) | (~d & c); g = (5 * i + 1) % 16; }
      else if (r === 2) { f = b1 ^ c ^ d; g = (3 * i + 5) % 16; }
      else { f = c ^ (b1 | ~d); g = 7 * i % 16; }
      const s = S[r * 4 + i % 4], t = d; d = c; c = b1;
      const x = (a + f + K[i] + w[j + g]) | 0;
      b1 = (b1 + (x << s | x >>> (32 - s))) | 0; a = t;
    }
    a0 = a0 + a | 0; b0 = b0 + b1 | 0; c0 = c0 + c | 0; d0 = d0 + d | 0;
  }
  return Uint8Array.from([a0, b0, c0, d0].flatMap(v => [0, 8, 16, 24].map(s => v >>> s & 255)));
}
const md5 = str => [...md5b(new TextEncoder().encode(str))].map(x => x.toString(16).padStart(2, '0')).join('');
// MD5 crypt ($1$), the password format the camera's libc and dropbear understand
function md5crypt(pw, salt) {
  const e = s => new TextEncoder().encode(s), cat = (...a) => { const o = new Uint8Array(a.reduce((n, x) => n + x.length, 0)); let i = 0; a.forEach(x => { o.set(x, i); i += x.length; }); return o; };
  const P = e(pw), S = e(salt), c = [P, e('$1$'), S];
  let f = md5b(cat(P, S, P));
  for (let l = P.length; l > 0; l -= 16) c.push(f.slice(0, Math.min(16, l)));
  for (let i = P.length; i; i >>= 1) c.push(i & 1 ? new Uint8Array(1) : P.slice(0, 1));
  f = md5b(cat(...c));
  for (let i = 0; i < 1000; i++) f = md5b(cat(i & 1 ? P : f, ...(i % 3 ? [S] : []), ...(i % 7 ? [P] : []), i & 1 ? f : P));
  const A = './0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz', b64 = (v, n) => { let s = ''; while (n--) { s += A[v & 63]; v >>= 6; } return s; };
  return '$1$' + salt + '$' + [[0, 6, 12], [1, 7, 13], [2, 8, 14], [3, 9, 15], [4, 10, 5]].map(([x, y, z]) => b64(f[x] << 16 | f[y] << 8 | f[z], 4)).join('') + b64(f[11], 2);
}
console.assert(md5crypt('password', 'saltsalt') === '$1$saltsalt$qjXMvbEw8oaL.CzflDtaK/', 'md5crypt');
console.assert(md5('') === 'd41d8cd98f00b204e9800998ecf8427e' && md5('abc') === '900150983cd24fb0d6963f7d28e17f72', 'md5');

// ---------- languages (English is the base; add a dictionary to add a language) ----------
const PT = {
  'Sign in to the camera.': 'Entre na câmera.', 'Create the user and password for this camera.': 'Crie o usuário e a senha desta câmera.',
  'User': 'Usuário', 'Password': 'Senha', 'Repeat the password': 'Repita a senha', 'Sign in': 'Entrar', 'Create': 'Criar', 'Sign out': 'Sair',
  'Status': 'Estado', 'Image': 'Imagem', 'Night vision and lights': 'Visão noturna e luzes', 'Video': 'Vídeo', 'Wi-Fi': 'Wi-Fi',
  'Date and time': 'Data e hora', 'System': 'Sistema', 'Refresh': 'Atualizar', 'Night vision': 'Visão noturna', 'Light': 'Luz',
  'Address': 'Endereço', 'Camera time': 'Hora da câmera', 'Running for': 'Ligada há', 'Memory card': 'Cartão de memória', 'Recording': 'Gravação', 'Record': 'Gravar', 'Always': 'Sempre', 'By schedule': 'Por horário', 'On motion': 'Com movimento', 'From': 'Das', 'Until': 'Até', 'Quality': 'Qualidade', 'Free on the card': 'Livre no cartão', 'Recordings': 'Gravações', 'Keep': 'Manter', 'Microphone': 'Microfone', 'The card fills': 'Encher o cartão', 'Keep until': 'Manter até', 'Schedule': 'Horário', 'Day': 'Dia', 'All hours': 'Todas', 'Show more': 'Mostrar mais', '1 day': '1 dia', '3 days': '3 dias', '7 days': '7 dias', '14 days': '14 dias', '30 days': '30 dias', 'Leave free': 'Deixar livre', 'Download': 'Baixar', 'Motion': 'Movimento', 'Motion detection': 'Detectar movimento', 'Sensitivity': 'Sensibilidade', 'Medium': 'Média', 'High': 'Alta', 'Low': 'Baixa', 'Send to': 'Enviar para', 'An ntfy topic on the home network, over HTTP': 'Um tópico do ntfy na rede de casa, por HTTP', 'Test notice': 'Aviso de teste', 'Webhook of an automation, over HTTP': 'Webhook de uma automação, por HTTP', 'Send': 'Enviar', 'Last motion': 'Último movimento', 'None yet': 'Nenhum ainda', 'Notice sent.': 'Aviso enviado.', 'The notice did not go out.': 'O aviso não saiu.', 'Memory': 'Memória',
  'Video addresses': 'Endereços do vídeo', 'Direction': 'Direção', 'Center': 'Centralizar', 'Front of the camera': 'Frente da câmera', 'Use as front': 'Usar como frente', 'The camera goes to the left and bottom ends. Then take it with the arrows to the right and top ends and tap Mark the end.': 'A câmera vai até o fim da esquerda e de baixo. Depois leve-a com as setas até o fim da direita e de cima e toque em Marcar o fim.', 'Up': 'Para cima', 'Down': 'Para baixo', 'Left': 'Para a esquerda', 'Right': 'Para a direita', 'The motor did not answer.': 'O motor não respondeu.', 'Brightness': 'Brilho', 'Contrast': 'Contraste', 'Saturation': 'Saturação', 'Sharpness': 'Nitidez',
  'Mirror': 'Espelhar', 'Upside down': 'De cabeça para baixo', 'Automatic': 'Automático', 'On': 'Ligada', 'Off': 'Desligada',
  'Status light': 'Luz de estado', 'Automatic: orange while connecting, blue on Wi-Fi.': 'Automático: laranja enquanto conecta, azul no Wi-Fi.',
  'Blue': 'Azul', 'Orange': 'Laranja', 'High definition': 'Alta definição', 'Low definition': 'Baixa definição',
  'Search networks': 'Procurar redes', 'Network name': 'Nome da rede', 'Network password': 'Senha da rede', 'Camera name': 'Nome da câmera',
  'Save and restart': 'Salvar e reiniciar', "Use this device's time": 'Usar a hora deste aparelho', 'Time zone': 'Fuso horário',
  'Time server': 'Servidor de hora', 'Save': 'Salvar', 'Current password': 'Senha atual', 'New password': 'Nova senha',
  'Change password': 'Trocar a senha', 'User and password of this page and of the video (RTSP).': 'Usuário e senha desta página e do vídeo (RTSP).',
  'Restart the video': 'Reiniciar o vídeo', 'Restart the camera': 'Reiniciar a câmera', 'Restart': 'Reiniciar', 'Log': 'Registro',
  'Cancel': 'Cancelar', 'Confirm': 'Confirmar', 'Running': 'Rodando', 'Stopped': 'Parado', 'Day': 'Dia', 'Night': 'Noite',
  'HTTPS': 'HTTPS', 'Use HTTPS': 'Usar HTTPS', 'Continue without HTTPS': 'Continuar sem HTTPS',
  'Protect the connection with HTTPS? The first time, the browser shows "Not secure", because the certificate is the camera\'s own: choose Advanced and continue.': 'Proteger a conexão com HTTPS? Na primeira vez, o navegador mostra "Não seguro", porque o certificado é da própria câmera: escolha Avançado e continue.',
  'Not connected': 'Sem conexão', 'Saved.': 'Salvo.', 'HTTPS certificate': 'Certificado HTTPS', 'Download the certificate': 'Baixar o certificado', 'The \'Not secure\' warning is expected: the connection is encrypted, but the certificate was made by the camera and the device does not know it. To remove it on Windows, download the certificate with the arrow and run once in PowerShell (only for your user): Import-Certificate -FilePath $HOME\\Downloads\\mijia360-free.crt -CertStoreLocation Cert:\\CurrentUser\\Root. On iPhone, open the downloaded certificate, install the profile in Settings and turn on trust in General, About, Certificate Trust Settings. If the camera address changes, download and install it again.': "O aviso de \"Não seguro\" é esperado: a conexão é cifrada, mas o certificado foi feito pela câmera e o aparelho não o conhece. Para tirar o aviso no Windows, baixe o certificado pela seta e rode uma vez no PowerShell (vale só para o seu usuário): Import-Certificate -FilePath $HOME\\Downloads\\mijia360-free.crt -CertStoreLocation Cert:\\CurrentUser\\Root. No iPhone, abra o certificado baixado, instale o perfil em Ajustes e ligue a confiança em Geral, Sobre, Confiança nos Certificados. Se o endereço da câmera mudar, baixe e instale de novo.", 'Saving...': 'Salvando...', 'Wrong user or password.': 'Usuário ou senha errados.',
  'The passwords are different.': 'As senhas são diferentes.',
  'The camera did not answer.': 'A câmera não respondeu.', 'Password changed.': 'Senha trocada.', 'Copied.': 'Copiado.', 'Copy': 'Copiar',
  'Restart the camera now?': 'Reiniciar a câmera agora?', 'The camera is restarting. Wait 1 minute.': 'A câmera está reiniciando. Espere 1 minuto.',
  'Save the Wi-Fi and restart the camera? If the data is wrong, put wifi.txt on the card to fix it.': 'Salvar o Wi-Fi e reiniciar a câmera? Se os dados estiverem errados, ponha o wifi.txt no cartão para corrigir.',
  'Searching...': 'Procurando...', 'No network found.': 'Nenhuma rede encontrada.', 'Use': 'Usar', 'Clock set.': 'Hora acertada.',
  'Video restarted.': 'Vídeo reiniciado.', 'Network': 'Rede', 'Address mode': 'Endereço', 'Fixed': 'Fixo',
  'Camera address': 'Endereço da câmera', 'Network mask': 'Máscara de rede', 'Gateway': 'Gateway', 'DNS server': 'Servidor DNS',
  'Proxy': 'Proxy', 'Language': 'Idioma', 'Sending the update': 'Enviando a atualização', 'Installing': 'Instalando', 'Restarting the camera': 'Reiniciando a câmera', 'Close': 'Fechar', 'Package installed.': 'Pacote instalado.', 'Updated': 'Atualizado', 'Version {1}': 'Versão {1}', 'Waiting for the camera...': 'Esperando a câmera...', 'The camera took too long. Reloading the page.': 'A câmera demorou. Recarregando a página.', 'Update failed': 'A atualização falhou', 'Remote access (SSH)': 'Acesso remoto (SSH)', 'Change the date on the video and restart the camera?': 'Mudar a data no vídeo e reiniciar a câmera?', 'SSH password (user root)': 'Senha do SSH (usuário root)',
  'Save the network and restart the camera? If the camera does not come back, remove the card, delete the NET_ lines from mijia360/config.txt and put the card back.': 'Salvar a rede e reiniciar a câmera? Se ela não voltar, tire o cartão, apague as linhas NET_ do mijia360/config.txt e ponha o cartão de volta.',
  'Turn on': 'Ativar', 'Keep me signed in': 'Manter conectado', 'MIT license': 'Licença MIT.', 'Version': 'Versão', 'Update': 'Atualizar', 'Choose file': 'Escolher arquivo', 'Choose the mijia360.tar of the new version. The camera restarts.': 'Escolha o mijia360.tar da versão nova. A câmera reinicia.', 'Updated. The camera is restarting.': 'Atualizado. A câmera está reiniciando.', 'Invalid package.': 'Pacote inválido.', 'Xiaomi firmware {1}': 'firmware Xiaomi {1}', 'Change user': 'Trocar o usuário', 'Create the SSH password': 'Criar a senha do SSH', 'Change the SSH password': 'Trocar a senha do SSH', 'SSH password': 'Senha do SSH', 'User: root': 'Usuário: root', 'Lights': 'Luzes', 'Name on the network': 'Nome na rede', 'Password set.': 'Senha definida.', 'Invalid value.': 'Valor inválido.', 'Date and time on the video': 'Data e hora no vídeo', 'Main stream': 'Fluxo principal', 'Light stream': 'Fluxo leve',
  '{1} of {2} used': '{1} de {2} usados', 'Signal {1}%': 'Sinal {1}%',
};
const LANG = localStorage.getItem('xf-lang') || '';   // chosen in System, per browser; empty follows the browser
const DIC = (LANG ? LANG === 'pt' : /^pt/i.test(navigator.language)) ? PT : {};
const t = (s, ...v) => (DIC[s] || s).replace(/\{(\d)\}/g, (_, i) => v[i - 1]);
const $ = id => document.getElementById(id);
document.documentElement.lang = DIC === PT ? 'pt-BR' : 'en';
document.querySelectorAll('[data-t]').forEach(e => { e.textContent = t(e.dataset.t); });
$('lang-select').value = LANG;
$('lang-select').onchange = e => { e.target.value ? localStorage.setItem('xf-lang', e.target.value) : localStorage.removeItem('xf-lang'); location.reload(); };
// ---------- balloon: one element fixed to the window, so no panel or list can hide it ----------
const tip = Object.assign(document.createElement('div'), { id: 'tip', hidden: true }); tip.setAttribute('role', 'tooltip'); document.body.append(tip);
function showTip(e) {
  const alvo = e.target.closest?.('[data-tip]'); if (!alvo) return;
  tip.textContent = alvo.dataset.tip; tip.hidden = false;
  const a = alvo.getBoundingClientRect(), d = tip.getBoundingClientRect(), m = 8;
  const below = a.bottom + m + d.height <= innerHeight;   // below when it fits, above otherwise
  tip.style.top = (below ? a.bottom + m : a.top - m - d.height) + 'px';
  tip.style.left = Math.max(m, Math.min(a.right - d.width, innerWidth - m - d.width)) + 'px';   // right-aligned, kept inside the window
}
function hideTip(e) { if (!e.relatedTarget?.closest?.('[data-tip]') || e.type === 'scroll') tip.hidden = true; }
document.addEventListener('pointerover', showTip); document.addEventListener('focusin', showTip);
document.addEventListener('pointerout', hideTip); document.addEventListener('focusout', hideTip);
addEventListener('scroll', hideTip, true);
document.querySelectorAll('[data-tip-t]').forEach(e => { e.dataset.tip = t(e.dataset.tipT); e.setAttribute('aria-label', e.dataset.tip); });
// focus ring only while moving with Tab
addEventListener('keydown', e => { if (e.key === 'Tab') document.documentElement.classList.add('key-hint'); });
addEventListener('pointerdown', () => document.documentElement.classList.remove('key-hint'));
$('ver-txt').textContent = 'mijia360-free ' + VERSION;

// ---------- list in the page style: wraps each select.field, the select keeps the value ----------
function choice(sel) {
  const box = document.createElement('div'), bt = document.createElement('button'), txt = document.createElement('span'), list = document.createElement('div');
  box.className = 'choice'; bt.type = 'button'; bt.className = 'field choose'; bt.setAttribute('aria-haspopup', 'listbox'); bt.setAttribute('aria-expanded', 'false');
  bt.innerHTML = '<svg class="i"><use href="#i-down"/></svg>'; bt.prepend(txt);
  list.className = 'floating'; list.setAttribute('role', 'listbox'); list.hidden = true;
  sel.replaceWith(box); box.append(sel, bt, list);
  const closeDlg = () => { list.hidden = true; bt.setAttribute('aria-expanded', 'false'); };
  sel.refresh = () => { txt.textContent = sel.selectedOptions[0]?.textContent || ''; };
  bt.onclick = () => {
    if (!list.hidden) return closeDlg();
    list.replaceChildren(...[...sel.options].map(o => {
      const b = document.createElement('button'); b.type = 'button'; b.className = 'opt'; b.setAttribute('role', 'option');
      b.textContent = o.textContent; b.setAttribute('aria-selected', o.value === sel.value);
      b.onclick = () => { closeDlg(); bt.focus(); if (sel.value !== o.value) { sel.value = o.value; sel.refresh(); sel.dispatchEvent(new Event('change')); } };
      return b;
    }));
    list.hidden = false; bt.setAttribute('aria-expanded', 'true');
    (list.querySelector('[aria-selected="true"]') || list.firstChild)?.focus();
  };
  box.addEventListener('keydown', e => { if (e.key === 'Escape') { closeDlg(); bt.focus(); } });
  document.addEventListener('click', e => { if (!box.contains(e.target)) closeDlg(); });
  sel.refresh();
}

// ---------- talking to the camera ----------
async function api(what, body) {
  const op = { headers: { 'Content-Type': 'application/x-mijia360' }, credentials: 'same-origin', signal: AbortSignal.timeout(what === 'update' ? 120000 : what === 'center' || what === 'ptz' ? 60000 : 20000) };   // never wait forever on a busy camera
  if (body) { op.method = 'POST'; op.body = Object.entries(body).map(([k, v]) => k + '=' + v).join('\n') + '\n'; }
  let r;
  try { r = await fetch('cgi-bin/api?' + what, op); } catch { throw new Error(t('The camera did not answer.')); }
  const j = await r.json().catch(() => ({ error: 'The camera did not answer.' }));   // broken answer: an error, never a stuck page
  if (r.status === 401) { showSignin(j); throw new Error(''); }
  if (!r.ok || j.error) throw new Error(j.error ? t(j.error) : t('The camera did not answer.'));
  return j;
}
let noticeTimer;
function notice(msg, bad) {
  if (!msg) return;
  const a = $('notice'); a.innerHTML = `<svg class="i"><use href="#i-${bad ? 'warning' : 'ok'}"/></svg><span></span>`;
  a.lastChild.textContent = msg; a.classList.toggle('bad', !!bad);
  clearTimeout(noticeTimer); noticeTimer = setTimeout(() => { a.textContent = ''; }, 3000);
}
const fail = e => notice(e.message, true);
function askConfirm(msg) {
  const d = $('confirm-dlg'); $('confirm-txt').textContent = msg; d.showModal();
  return new Promise(ok => d.querySelectorAll('button').forEach(b => { b.onclick = () => { d.close(); ok(b.value === 'yes'); }; }));
}
const noQuotes = s => !/["\\\n\r]/.test(s);

// ---------- sign in / first access ----------
let camState = {}, nonce = '';
const SECURE = location.protocol === 'https:';
const goTo = https => { location.href = (https ? 'https://' : 'http://') + location.hostname + '/'; };
function hideSplash() { const s = $('splash'); if (s && !s.classList.contains('leaving')) { s.classList.add('leaving'); setTimeout(() => s.remove(), 400); } }
function showSignin(j) {
  hideSplash();
  nonce = j.nonce || '';
  $('system').hidden = true; $('signin').hidden = false;
  const create = !!j.setup;
  $('signin').dataset.create = create ? '1' : '';
  $('signin-msg').textContent = create ? t('Create the user and password for this camera.') : '';
  $('signin-msg').hidden = !create;
  $('e-bt').textContent = t(create ? 'Create' : 'Sign in');
  $('e-pass2-l').hidden = !create; $('e-pass2').required = create;
  $('e-pass').autocomplete = create ? 'new-password' : 'current-password';
  askHttps(false); $('e-user').focus();
}
// a new camera opens on plain HTTP, with no browser warning; HTTPS is offered right after the password is created
function askHttps(yes) {
  $('form-signin').classList.toggle('asking', yes); $('https-ask').hidden = !yes;
  if (yes) { $('signin-msg').hidden = false; $('signin-msg').textContent = t('Protect the connection with HTTPS? The first time, the browser shows "Not secure", because the certificate is the camera\'s own: choose Advanced and continue.'); $('https-yes').focus(); }
}
$('https-yes').onclick = () => api('set', { HTTPS: 1 }).then(() => goTo(true), e => { $('signin-msg').textContent = e.message; });
$('https-no').onclick = () => load();
$('form-signin').onsubmit = async ev => {
  ev.preventDefault();
  const u = $('e-user').value.trim(), p = $('e-pass').value, err = $('e-error');
  err.textContent = '';
  if (!/^[A-Za-z0-9._-]{1,32}$/.test(u)) { err.textContent = t('Wrong user or password.'); return; }
  const ha1 = md5(u + ':' + REALM + ':' + p), bt = $('e-bt');
  bt.disabled = true; bt.classList.add('loading');
  try {
    if ($('signin').dataset.create) {
      if (p !== $('e-pass2').value) { err.textContent = t('The passwords are different.'); return; }
      await api('setup', { user: u, ha1, keep: $('e-remember').checked ? 1 : 0, https: SECURE ? 1 : 0 });
      if (!SECURE) { $('e-pass').value = $('e-pass2').value = ''; askHttps(true); return; }
    } else await api('login', { user: u, proof: md5(ha1 + ':' + nonce), keep: $('e-remember').checked ? 1 : 0, https: SECURE ? 1 : 0 });
    $('e-pass').value = $('e-pass2').value = '';
    await load();
  } catch (e) {
    err.textContent = e.message || t('Wrong user or password.');
    api('state').catch(() => {}); // fresh nonce
  } finally { bt.disabled = false; bt.classList.remove('loading'); }
};
$('signout').onclick = () => api('logout', { x: 1 }).finally(() => location.reload());

// ---------- pages ----------
document.querySelectorAll('.cat').forEach(b => b.onclick = () => {
  document.querySelectorAll('.cat').forEach(x => x.removeAttribute('aria-current'));
  b.setAttribute('aria-current', 'page');
  document.querySelectorAll('.page').forEach(p => p.classList.toggle('on', p.id === 'p-' + b.dataset.p));
  if (b.dataset.p === 'system') readLog();
  if (b.dataset.p === 'recording') readRecs();
  openMenu(false);
});
function openMenu(yes) { if (yes) scrollTo(0, 0);   // in the home screen app the page scrolls and the bar with it: the menu opens under the bar
  $('menu').classList.toggle('open', yes); $('menu-btn').setAttribute('aria-expanded', yes); }
$('menu-btn').onclick = () => openMenu(!$('menu').classList.contains('open'));
document.addEventListener('click', e => { if (!e.target.closest('#menu, #menu-btn')) openMenu(false); });
document.addEventListener('keydown', e => { if (e.key === 'Escape') openMenu(false); });

function duration(s) {
  const d = Math.floor(s / 86400), h = Math.floor(s % 86400 / 3600), m = Math.floor(s % 3600 / 60);
  return (d ? d + 'd ' : '') + (d || h ? h + 'h ' : '') + m + 'min';
}
const size = kb => kb >= 1048576 ? new Intl.NumberFormat(document.documentElement.lang, { maximumFractionDigits: 1 }).format(kb / 1048576) + ' GB' : Math.round(kb / 1024) + ' MB';

function render(j) {
  hideSplash();
  camState = j; window.directionState?.(j);
  $('signin').hidden = true; $('system').hidden = false;
  $('b-name').textContent = j.name || '';
  $('s-night').textContent = t(j.ir === 'night' ? 'Night' : 'Day');
  document.body.style.setProperty('--lamp', { blue: '#3d8bff', orange: '#ff9a1f' }[j.led] || '#14171d');
  $('s-wifi').textContent = j.ssid ? j.ssid + (j.signal ? ' - ' + t('Signal {1}%', j.signal) : '') : t('Not connected');
  $('s-ip').textContent = j.ip || '';
  $('s-time').textContent = $('h-now').textContent = j.time || '';
  $('s-uptime').textContent = duration(j.uptime || 0);
  $('s-card').textContent = j.card_total ? t('{1} of {2} used', size(j.card_used), size(j.card_total)) : '';
  $('m-url').value = j.cfg.MD_URL || ''; $('m-ha').value = j.cfg.MD_HA || ''; $('m-last').textContent = j.md_last || t('None yet');
  $('s-kernel').textContent = j.kernel || '';
  $('s-mem').textContent = j.mem_total ? t('{1} of {2} used', size(j.mem_used), size(j.mem_total)) : '';
  const box = $('addresses'); box.replaceChildren();
  [['Main stream', 'full', '1280x720']].forEach(([label, p, res]) => {
    const url = 'rtsp://' + location.hostname + '/' + p, c = document.createElement('div'), s = document.createElement('span'), code = document.createElement('code'), b = document.createElement('button');
    c.className = 'access'; s.textContent = t(label) + ' - ' + res; code.textContent = url;
    b.className = 'mini'; b.type = 'button'; b.dataset.tip = t('Copy'); b.setAttribute('aria-label', t('Copy'));
    b.innerHTML = '<svg class="i"><use href="#i-copy"/></svg>';
    b.onclick = () => (navigator.clipboard ? navigator.clipboard.writeText(url) : Promise.reject()).then(() => notice(t('Copied.')), () => notice(url));
    c.append(s, code, b); box.append(c);
  });
  // settings
  document.querySelectorAll('.slider').forEach(f => { f.value = j.cfg[f.dataset.k] ?? f.max / 2; paint(f); });
  document.querySelectorAll('.switch-ctl').forEach(c => c.setAttribute('aria-checked', (j.cfg[c.dataset.k] ?? ({ OSD: '1', HTTPS: SECURE ? '1' : '0' }[c.dataset.k] || '0')) === '1'));
  document.querySelectorAll('select[data-k]').forEach(s => { s.value = j.cfg[s.dataset.k] || s.options[0].value; });
  $('w-ssid').value = j.ssid || ''; $('w-name').value = j.cfg.HOSTNAME || '';
  const tz = j.cfg.TZ || 'UTC0';   // a zone written by hand in config.txt still shows
  if (![...$('h-tz').options].some(o => o.value === tz)) $('h-tz').append(new Option(tz, tz));
  $('h-tz').value = tz;
  document.querySelectorAll('select.field').forEach(s => s.refresh?.()); timeWindow(); $('h-ntp').value = j.cfg.NTP || '';
  $('about-ver').textContent = VERSION;
  $('about-cam').textContent = [MODELS[j.model] || j.model, j.stock && t('Xiaomi firmware {1}', j.stock)].filter(Boolean).join(' - ');
  if (document.activeElement !== $('s-user') && !$('modal-user').open) $('s-user').value = j.user || '';   // never over what is being typed
  $('ssh-change-l').hidden = !j.ssh_pass;
  ['NET_IP', 'NET_MASK', 'NET_GW', 'NET_DNS', 'PROXY'].forEach(k => { $('n-' + k).value = j.cfg[k] || ''; });
  netMode();
}
function netMode() { const pinned = $('n-mode').value === 'manual'; document.querySelectorAll('.fixed-only').forEach(l => { l.hidden = !pinned; }); $('n-NET_IP').required = $('n-NET_MASK').required = pinned; }
// right after a restart the camera can miss the first answers: try again quietly before showing an error
async function load(attempt = 0) {
  try { const j = await api('state'); if (j.auth) render(j); }
  catch (e) {
    if (!e.message) return;
    if (attempt < 4) { await new Promise(r => setTimeout(r, 3000)); return load(attempt + 1); }
    if ($('splash')) showSignin({}); fail(e);   // no answer on opening: the sign-in screen, never a stuck splash
  }
}
$('refresh').onclick = () => load();

function paint(f) { f.nextElementSibling.value = f.value; f.style.setProperty('--p', f.value / f.max * 100); }
// the toast shows at once that the camera is working, then turns into the answer: a save takes up to a few seconds
function saving() {
  const a = $('notice'); clearTimeout(noticeTimer);
  a.innerHTML = '<span class="spin"></span><span></span>'; a.lastChild.textContent = t('Saving...'); a.classList.remove('bad');
}
const save = obj => { saving(); return api('set', obj).then(j => { notice(t('Saved.')); render(j); }).catch(e => { fail(e); load(); }); };
document.querySelectorAll('.slider').forEach(f => {
  f.oninput = () => paint(f);
  f.onchange = () => save({ [f.dataset.k]: f.value });
});
document.querySelectorAll('.switch-ctl').forEach(c => c.onclick = async () => {
  const v = c.getAttribute('aria-checked') === 'true' ? '0' : '1';
  // the date is drawn by the camera's own video app, which reads it only when it starts
  if (c.dataset.k === 'OSD') { if (!await askConfirm(t('Change the date on the video and restart the camera?'))) return; c.setAttribute('aria-checked', v === '1'); try { await api('set', { OSD: v }); await api('action', { do: 'reboot' }); notice(t('The camera is restarting. Wait 1 minute.')); } catch (e) { fail(e); } return; }
  if (c.dataset.k === 'SSH' && v === '1' && !camState.ssh_pass) { sshPasswd(true); return; }   // first time: create the password, then it turns on
  c.setAttribute('aria-checked', v === '1');
  if (c.dataset.k === 'HTTPS') { saving(); api('set', { HTTPS: v }).then(() => goTo(v === '1'), e => { fail(e); load(); }); return; }   // the page moves to the other address
  save(c.dataset.k === 'MD' ? { MD: v, MD_LANG: DIC === PT ? 'pt' : 'en' } : { [c.dataset.k]: v });   // the notice goes out in the page's language
});
document.querySelectorAll('select[data-k]:not([data-pair])').forEach(s => s.onchange = () => save({ [s.dataset.k]: s.value }));

// Wi-Fi
$('search-btn').onclick = async () => {
  const tb = $('networks'); $('networks-panel').hidden = false; tb.innerHTML = '<tr><td class="muted"></td></tr>'; tb.querySelector('td').textContent = t('Searching...');
  try {
    const j = await api('scan'); tb.replaceChildren();
    if (!j.nets.length) { tb.innerHTML = '<tr><td class="muted"></td></tr>'; tb.querySelector('td').textContent = t('No network found.'); return; }
    j.nets.forEach(n => {
      const tr = document.createElement('tr'), a = document.createElement('td'), b = document.createElement('td'), c = document.createElement('td'), bt = document.createElement('button');
      a.textContent = n.ssid; b.className = 'muted'; b.textContent = t('Signal {1}%', n.signal); c.className = 'end-col';
      bt.className = 'btn quiet'; bt.type = 'button'; bt.textContent = t('Use'); bt.onclick = () => { $('w-ssid').value = n.ssid; $('w-pass').focus(); };
      c.append(bt); tr.append(a, b, c); tb.append(tr);
    });
  } catch (e) { $('networks-panel').hidden = true; fail(e); }
};
$('form-wifi').onsubmit = async ev => {
  ev.preventDefault();
  const ssid = $('w-ssid').value, pass = $('w-pass').value;
  if (!noQuotes(ssid) || !noQuotes(pass)) { notice('" \\', true); return; }
  if (!await askConfirm(t('Save the Wi-Fi and restart the camera? If the data is wrong, put wifi.txt on the card to fix it.'))) return;
  const o = { WIFI_SSID: ssid, WIFI_PASS: pass };
  try { await api('set', o); await api('action', { do: 'reboot' }); notice(t('The camera is restarting. Wait 1 minute.')); } catch (e) { fail(e); }
};

// fields save by themselves when they lose focus with a new value
$('w-name').onchange = e => { if (e.target.reportValidity()) save({ HOSTNAME: e.target.value.trim() }); };
// network: applied at boot, so saving restarts the camera
$('n-mode').addEventListener('change', netMode);
$('form-net').onsubmit = async ev => {
  ev.preventDefault();
  if (!await askConfirm(t('Save the network and restart the camera? If the camera does not come back, remove the card, delete the NET_ lines from mijia360/config.txt and put the card back.'))) return;
  const o = { NET_MODE: $('n-mode').value, PROXY: $('n-PROXY').value.trim() };
  if (o.NET_MODE === 'manual') ['NET_IP', 'NET_MASK', 'NET_GW', 'NET_DNS'].forEach(k => { o[k] = $('n-' + k).value.trim(); });
  try { await api('set', o); await api('action', { do: 'reboot' }); notice(t('The camera is restarting. Wait 1 minute.')); } catch (e) { fail(e); }
};
// SSH password: only the MD5 crypt leaves the page
function sshPasswd(enable) {
  const f = $('form-ssh'); f.dataset.enable = enable ? '1' : '';
  $('ssh-ok').textContent = t(enable ? 'Turn on' : 'Save');
  $('ssh-title').textContent = t(enable ? 'Create the SSH password' : 'Change the SSH password');
  $('modal-ssh').showModal(); $('ssh-pass').focus();
}
function closeSsh() { $('modal-ssh').close(); $('ssh-pass').value = $('ssh-pass2').value = ''; }
$('ssh-change').onclick = () => sshPasswd(false);
$('ssh-cancel').onclick = closeSsh;
$('form-ssh').onsubmit = async ev => {
  ev.preventDefault();
  if ($('ssh-pass').value !== $('ssh-pass2').value) { notice(t('The passwords are different.'), true); return; }
  const saltStr = [...crypto.getRandomValues(new Uint8Array(8))].map(x => './0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz'[x & 63]).join('');
  const o = { SSH_HASH: md5crypt($('ssh-pass').value, saltStr) }; if (ev.target.dataset.enable) o.SSH = '1';
  const bt = $('ssh-ok'); bt.disabled = true; bt.classList.add('loading');   // the first start makes the host key: several seconds
  try { const j = await api('set', o); closeSsh(); notice(t('Password set.')); render(j); } catch (e) { fail(e); }
  finally { bt.disabled = false; bt.classList.remove('loading'); }
};

// date and time: fixed offsets in POSIX form (the sign is inverted in POSIX)
// shortcut: no daylight saving rules, add named zones if someone needs them
for (let h = -12; h <= 14; h++) {
  const o = document.createElement('option'), hh = String(Math.abs(h)).padStart(2, '0'), s = h < 0 ? '-' : '+';
  o.value = h === 0 ? 'UTC0' : `<${s}${hh}>${-h}`; o.textContent = h === 0 ? 'UTC' : `UTC${s}${hh}:00`; $('h-tz').append(o);
}
document.querySelectorAll('select.hour').forEach(s => { for (let h = 0; h < 24; h++) s.add(new Option(String(h).padStart(2, '0') + ':00', h)); });
document.querySelectorAll('select.field').forEach(choice);
$('h-tz').onchange = () => save({ TZ: $('h-tz').value });
$('h-ntp').onchange = () => save({ NTP: $('h-ntp').value.trim() });
$('m-ha').onchange = () => save({ MD_HA: $('m-ha').value.trim() });
$('m-url').onchange = () => save({ MD_URL: $('m-url').value.trim().replace(/\/+$/, ''), MD_LANG: DIC === PT ? 'pt' : 'en' });
$('h-pc').onclick = () => api('time', { local: new Date(Date.now() - new Date().getTimezoneOffset() * 60000).toISOString().slice(0, 19).replace('T', ' ') }).then(j => { notice(t('Clock set.')); render(j); }).catch(fail);

// password
function closePassword() { $('modal-passwd').close(); $('form-passwd').reset(); }
// the digest hash carries the user name, so a new name needs the password to rebuild it
$('s-user').onchange = () => {
  const u = $('s-user'); u.value = u.value.trim();
  if (u.value === camState.user) return;
  if (!u.checkValidity()) { u.value = camState.user || ''; notice(t('Invalid value.'), true); return; }
  $('modal-user').showModal(); $('u-passwd').focus();
};
function closeUser() { $('modal-user').close(); $('form-user').reset(); $('s-user').value = camState.user || ''; }
$('user-cancel').onclick = closeUser;
$('form-user').onsubmit = async ev => {
  ev.preventDefault();
  const u = $('s-user').value, p = $('u-passwd').value;
  try {
    const { nonce: n } = await api('nonce');
    await api('password', { user: u, ha1: md5(u + ':' + REALM + ':' + p), proof: md5(md5(camState.user + ':' + REALM + ':' + p) + ':' + n) });
    camState.user = u; closeUser(); notice(t('Saved.')); load();
  } catch (e) { fail(e); }
};
$('passwd-open').onclick = () => { $('modal-passwd').showModal(); $('s-current').focus(); };
$('passwd-cancel').onclick = closePassword;
// about and update
const MODELS = { 'chuangmi.camera.v2': 'Mijia 360 720p' };
// the native file field inside the label opens the picker: script clicks on a hidden field are refused by some browsers
$('upload-file').onchange = async () => {
  const f = $('upload-file').files[0]; $('upload-file').value = '';
  if (!f) return;
  const step = (txt, pct) => {   // pct: number = real progress, null = no end known
    $('upd-txt').textContent = txt; $('upd-bar').classList.toggle('endless', pct == null);
    $('upd-bar').style.setProperty('--p', pct ?? 0); $('upd-pct').textContent = pct == null ? '' : pct + '%';
  };
  const msg = (txt, bad) => { $('upd-msg').textContent = txt; $('upd-msg').classList.toggle('bad', !!bad); };
  msg(''); $('upd-close').hidden = true; step(t('Sending the update'), 0); $('updating').showModal();
  try {
    // XMLHttpRequest: fetch has no upload progress
    const j = await new Promise((ok, err) => {
      const x = new XMLHttpRequest(); x.open('POST', 'cgi-bin/api?update'); x.setRequestHeader('Content-Type', 'application/x-mijia360'); x.timeout = 120000;
      x.upload.onprogress = e => { if (e.lengthComputable) step(e.loaded < e.total ? t('Sending the update') : t('Installing'), e.loaded < e.total ? Math.round(e.loaded * 100 / e.total) : null); };
      x.onload = () => { let r = {}; try { r = JSON.parse(x.responseText); } catch {} x.status === 200 && !r.error ? ok(r) : err(new Error(r.error ? t(r.error) : t('The camera did not answer.'))); };
      x.onerror = x.ontimeout = () => err(new Error(t('The camera did not answer.')));
      x.send(f);
    });
    step(t('Restarting the camera'), null); msg(t('Package installed.'));
    // back when it answers again after having gone away, or after 3 minutes in any case
    const end = Date.now() + 180000; let dropped = false;
    await new Promise(r => setTimeout(r, 10000));
    while (Date.now() < end) {
      try {
        const r = await fetch('cgi-bin/api?state', { headers: { 'Content-Type': 'application/x-mijia360' }, credentials: 'same-origin', signal: AbortSignal.timeout(3000) });
        if (dropped && r.status) { const v = (await r.json().catch(() => ({}))).version; step(t('Updated'), 100); msg(v ? t('Version {1}', v) : ''); break; }
      } catch { dropped = true; msg(t('Waiting for the camera...')); }
      await new Promise(r => setTimeout(r, 3000));
    }
    if (Date.now() >= end) msg(t('The camera took too long. Reloading the page.'), true);
    await new Promise(r => setTimeout(r, 2000));
    location.reload();
  } catch (e) { step(t('Update failed'), 0); msg(e.message, true); $('upd-close').hidden = false; $('upd-close').focus(); }
};
$('upd-close').onclick = () => $('updating').close();
$('updating').oncancel = e => e.preventDefault();   // Esc must not hide it mid-update
$('form-passwd').onsubmit = async ev => {
  ev.preventDefault();
  const u = camState.user, newer = $('s-new').value;
  if (newer !== $('s-new2').value) { notice(t('The passwords are different.'), true); return; }
  try {
    const { nonce: n } = await api('nonce');
    const old = md5(camState.user + ':' + REALM + ':' + $('s-current').value);
    await api('password', { user: u, ha1: md5(u + ':' + REALM + ':' + newer), proof: md5(old + ':' + n) });
    closePassword(); notice(t('Password changed.')); load();
  } catch (e) { fail(e); }
};

// system
document.querySelectorAll('[data-action]').forEach(b => b.onclick = async () => {
  if (b.dataset.action === 'reboot' && !await askConfirm(t('Restart the camera now?'))) return;
  try { await api('action', { do: b.dataset.action }); notice(t({ reboot: 'The camera is restarting. Wait 1 minute.', mdtest: 'Notice sent.' }[b.dataset.action] || 'Video restarted.')); } catch (e) { fail(e); }
});
// ---------- recording: the pieces on the card, newest first ----------
function timeWindow() { const v = document.querySelector('select[data-k="REC"]').value === 'schedule'; $('g-from').hidden = !v; }
document.querySelector('select[data-k="REC"]').addEventListener('change', timeWindow);
let loadingRecs = false, recordings = [], count = 10;
// Newest 10 first, more on request; a day and an hour filter the list (names are YYYY-MM-DD_HH-MM-SS.mp4)
function listRecs() {
  const day = $('g-day').value, hour = $('g-hour').value;
  const found = recordings.filter(r => (!day || r.n.startsWith(day)) && (!hour || r.n.slice(11, 13) === hour));
  const list = $('g-list'); list.replaceChildren();
  if (!found.length) { const l = document.createElement('div'); l.className = 'row'; l.innerHTML = '<span class="val"></span>'; l.firstChild.textContent = t('None yet'); list.append(l); }
  for (const r of found.slice(0, count)) {
    const [d, h] = r.n.slice(0, 16).split('_'), [, month, day] = d.split('-');
    const l = document.createElement('div'); l.className = 'row';
    l.innerHTML = '<span class="lbl"></span><span class="val"></span><a class="mini" download><svg class="i"><use href="#i-save"/></svg></a>';
    l.children[0].textContent = day + '/' + month + ' ' + h.replace('-', ':');
    l.children[1].textContent = size(Math.round(r.s / 1024));
    l.children[2].href = 'cgi-bin/api?rec&f=' + r.n; l.children[2].dataset.tip = t('Download'); l.children[2].setAttribute('aria-label', t('Download'));
    list.append(l);
  }
  $('g-more-l').hidden = found.length <= count;
}
$('g-day').addEventListener('change', () => { count = 10; listRecs(); });
$('g-hour').addEventListener('change', () => { count = 10; listRecs(); });
$('g-more').addEventListener('click', () => { count += 10; listRecs(); });
function readRecs() {
  if (loadingRecs) return;   // one at a time: piled-up requests froze the camera
  loadingRecs = true;
  api('recs').finally(() => { loadingRecs = false; }).then(j => {
    $('g-free').textContent = size(j.free);
    recordings = j.recs; count = 10; listRecs();
  }).catch(fail);
}
$('g-refresh').onclick = readRecs;

function readLog() { api('log').then(j => { $('log').textContent = j.log; }).catch(fail); }
$('log-bt').onclick = readLog;

load();
setInterval(() => { if (!$('system').hidden && !document.hidden) load(); }, 15000);

// ---------- direction (pan and tilt) ----------
// tap an arrow: 1 step (fine aim: 4 skipped over the front); drag the ball: on release it moves on the stronger axis, the whole travel at the rim
(() => {
  const d = $('dpad'), ball = $('ball'); let busy = false;
  const travel = { h: 60, v: 15 };   // base travel measured on the camera; start.sh pan stops at both ends
  async function move(axis, steps) {
    if (busy || !steps) return; busy = true; d.classList.add('busy');
    try { await api('ptz', { axis, steps }); } catch (e) { fail(e); } finally { busy = false; d.classList.remove('busy'); }
  }
  window.directionState = () => {};
  const centerBtn = $('center-btn');
  centerBtn.addEventListener('click', async () => {
    if (busy) return; busy = true; d.classList.add('busy'); centerBtn.disabled = true;
    try { await api('center', {}); } catch (e) { fail(e); } finally { busy = false; d.classList.remove('busy'); centerBtn.disabled = false; }
  });
  // Front of the camera: 1 step at a time with the head in view, then the spot is kept for Center and the boot
  const fm = $('modal-front');
  $('front-btn').addEventListener('click', () => fm.showModal());
  $('front-cancel').addEventListener('click', () => fm.close());
  $('front-l').addEventListener('click', () => move('h', -1));
  $('front-r').addEventListener('click', () => move('h', 1));
  $('front-save').addEventListener('click', async () => {
    if (busy) return; busy = true;
    try { await api('front', {}); fm.close(); } catch (e) { fail(e); } finally { busy = false; }
  });
  d.querySelectorAll('.arrow').forEach(b => b.addEventListener('click', () => move(b.dataset.axis, +b.dataset.steps)));
  let startPt = null, dx = 0, dy = 0;
  const radius = () => d.clientWidth / 2 - ball.clientWidth / 2;
  ball.addEventListener('pointerdown', e => { startPt = [e.clientX, e.clientY]; dx = dy = 0; ball.setPointerCapture(e.pointerId); ball.classList.add('dragging'); });
  ball.addEventListener('pointermove', e => {
    if (!startPt) return;
    dx = e.clientX - startPt[0]; dy = e.clientY - startPt[1];
    const r = radius(), m = Math.hypot(dx, dy); if (m > r) { dx = dx * r / m; dy = dy * r / m; }
    ball.style.transform = 'translate(calc(-50% + ' + dx + 'px), calc(-50% + ' + dy + 'px))';
  });
  const release = () => {
    if (!startPt) return; startPt = null; ball.classList.remove('dragging'); ball.style.transform = '';
    // at the rim the whole travel, so one drag reaches the end; the API stops at the limit
    const r = radius(), h = Math.abs(dx) >= Math.abs(dy), v = h ? dx : -dy, total = h ? travel.h : travel.v;
    const n = Math.min(99, Math.round(Math.abs(v) / r * total));
    if (n >= 1) move(h ? 'h' : 'v', Math.sign(v) * n);
  };
  ball.addEventListener('pointerup', release); ball.addEventListener('pointercancel', release);
})();
