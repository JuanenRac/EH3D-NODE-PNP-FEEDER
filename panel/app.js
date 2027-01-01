// =============================================================================
// EH3D-NODE-PNP-FEEDER - panel/app.js
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-FEEDER panel - the app. Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
// TEXT (panel/text.js, the eight languages) is joined in front of this file at build time. Whatever comes from the node or the air (network names, user names, the log) is only ever put in the page as
// text (textContent), never as markup.
'use strict';

const app = document.getElementById('app');
const LANGS = ['en', 'es', 'de', 'fr', 'it', 'ja', 'zh', 'pt'];
let lang = (localStorage.getItem('eh3d-lang') || navigator.language || 'en').slice(0, 2).toLowerCase();
if (!LANGS.includes(lang)) lang = 'en';
let session = {};
let view = 'overview';
let logFrom = 0;
let logTimer = null;

const t = (key) => (TEXT[lang] && TEXT[lang][key]) || TEXT.en[key] || key;

// Makes an element: el('button', {class: 'b', onclick: f}, 'label', child...)
function el(tag, attrs, ...kids) {
  const node = document.createElement(tag);
  for (const [name, value] of Object.entries(attrs || {})) {
    if (name.startsWith('on')) node.addEventListener(name.slice(2), value);
    else if (name === 'value') node.value = value;
    else if (name === 'checked') node.checked = !!value;
    else if (value !== false && value != null) node.setAttribute(name, value === true ? '' : value);
  }
  for (const kid of kids.flat()) if (kid != null) node.append(kid instanceof Node ? kid : document.createTextNode(String(kid)));
  return node;
}

async function api(method, route, body) {
  const options = { method, headers: { 'X-Requested-With': 'eh3d' }, credentials: 'same-origin' };
  if (body !== undefined) { options.headers['Content-Type'] = 'application/json'; options.body = JSON.stringify(body); }
  const response = await fetch('/api/v1/' + route, options);
  const data = await response.json().catch(() => ({}));
  if (response.status === 401 && route !== 'login') { session.authenticated = false; render(); }
  if (!response.ok) { const error = new Error(data.error || String(response.status)); error.data = data; throw error; }
  return data;
}

// The message of a refusal: the known codes are translated; a settings problem names the field.
function explain(error) {
  const data = error.data || {};
  if (data.problems) return t('err_invalid') + ': ' + data.problems.map((p) => p.path + ' (' + p.code + ')').join(', ');
  const known = TEXT.en['err_' + error.message] ? t('err_' + error.message) : error.message;
  return data.wait_s ? known + ' (' + data.wait_s + ' s)' : known;
}

function field(label, input) { return el('div', { class: 'field' }, el('label', null, label), input); }
function input(type, value, attrs) { return el('input', Object.assign({ type, value: value || '' }, attrs)); }
function select(options, value) {
  return el('select', { value }, options.map(([id, label]) => el('option', { value: id, selected: id === value }, label)));
}
function check(label, on) {
  const box = el('input', { type: 'checkbox', checked: on });
  return [el('label', { class: 'check' }, box, label), box];
}
function card(title, ...kids) { return el('section', { class: 'card' }, el('h2', null, title), ...kids); }
function button(label, action, extra) { return el('button', { class: 'b ' + (extra || ''), type: 'button', onclick: action }, label); }
function pairs(list) { return el('dl', { class: 'kv' }, list.map(([k, v]) => [el('dt', null, k), el('dd', null, v)])); }

// Runs an action and writes what happened next to the button that asked.
function run(status, action) {
  return async () => {
    status.className = 'hint';
    status.textContent = t('working');
    try { status.textContent = (await action()) || t('done'); } catch (error) { status.className = 'err'; status.textContent = explain(error); }
  };
}

function langSelect() {
  const picker = select(LANGS.map((id) => [id, TEXT[id].language_name]), lang);
  picker.className = 'lang';
  picker.setAttribute('aria-label', t('language'));
  picker.addEventListener('change', () => { lang = picker.value; localStorage.setItem('eh3d-lang', lang); render(); });
  return picker;
}

// ---- the first set-up and the login ----------------------------------------------------------------------------------------------

function gate(title, ...kids) {
  app.replaceChildren(el('div', { class: 'center' }, el('div', { class: 'login' }, el('h1', null, title), el('p', { class: 'muted' }, session.node_id || ''), ...kids, langSelect())));
}

function setupView() {
  const code = input('text', '', { autocomplete: 'off' });
  const user = input('text', 'admin', { autocomplete: 'username' });
  const password = input('password', '', { autocomplete: 'new-password' });
  const ssid = input('text', '');
  const wifiPassword = input('password', '', { autocomplete: 'off' });
  const ownKey = input('password', '', { autocomplete: 'new-password' });
  const status = el('p', { class: 'hint' });
  gate(t('setup_title'), el('p', { class: 'muted' }, t('setup_help')), field(t('setup_code'), code), field(t('user'), user), field(t('password'), password),
    field(t('wifi_name_optional'), ssid), field(t('wifi_password'), wifiPassword),
    field(t('own_key_optional'), ownKey), el('p', { class: 'muted' }, t('own_key_hint')),
    button(t('create'), run(status, async () => {
      const made = await api('POST', 'setup', { code: code.value.trim().toUpperCase(), user: user.value, password: password.value, language: lang, wifi_ssid: ssid.value, wifi_password: wifiPassword.value, ap_password: ownKey.value });
      return made.ap_password ? t('own_key_note') + ' ' + made.ap_ssid + ' / ' + made.ap_password + ' - ' + t('restarting') : t('restarting');
    }), 'primary'), status);
}

function loginView() {
  const user = input('text', '', { autocomplete: 'username' });
  const password = input('password', '', { autocomplete: 'current-password' });
  const [rememberLabel, remember] = check(t('remember'), false);
  const status = el('p', { class: 'hint' });
  const enter = run(status, async () => { await api('POST', 'login', { user: user.value, password: password.value, remember: remember.checked }); await refresh(); });
  password.addEventListener('keydown', (event) => { if (event.key === 'Enter') enter(); });
  gate(t('login_title'), field(t('user'), user), field(t('password'), password), rememberLabel, button(t('login'), enter, 'primary'), status);
}

// ---- the pages -------------------------------------------------------------------------------------------------------------------

async function overviewPage() {
  const s = await api('GET', 'status');
  const n = s.network;
  return [el('p', { class: 'note info' }, t('no_outputs')),
    el('div', { class: 'grid' },
      card(t('node'), pairs([[t('name'), s.name], [t('firmware'), s.version], [t('uptime'), Math.floor(s.uptime_s / 60) + ' min'], [t('last_restart'), s.reset_reason]])),
      card(t('network'), pairs([[t('address'), n.ip || '-'], ['MAC', n.mac], [t('wifi_name'), n.sta_connected ? n.sta_ssid + ' (' + n.sta_rssi + ' dBm)' : (n.sta_error || '-')],
        [t('access_point'), n.ap_active ? n.ap_ssid : '-']])))];
}

// A settings file loaded back: its values are proposed in the forms and loading it saves nothing. The node keeps its own id and name.
let imported = null;
let importNote = null;  // what the backup card says after a file was loaded

async function readConfig() {
  const c = (await api('GET', 'config')).config;
  if (!imported) return c;
  if (imported.uplink && (session.ethernet || imported.uplink === 'wifi')) c.uplink = imported.uplink;
  for (const part of ['sta', 'ap', 'ip', 'machine']) {
    const into = c[part], from = imported[part];
    if (!into || !from || typeof from !== 'object') continue;
    for (const key of Object.keys(into)) if (!key.endsWith('_set') && typeof into[key] === typeof from[key]) into[key] = from[key];
    for (const secret of ['password', 'token']) if (typeof from[secret] === 'string' && from[secret]) into[secret] = from[secret];
  }
  return c;
}

function backupCard() {
  const password = input('password', '', { autocomplete: 'current-password' });
  const file = el('input', { type: 'file', accept: '.json,application/json' });
  const status = el('p', { class: importNote ? importNote[0] : 'hint' }, importNote ? t(importNote[1]) : '');
  importNote = null;
  file.addEventListener('change', async () => {
    let doc = null;
    try { doc = JSON.parse(await file.files[0].text()); } catch (error) { doc = null; }
    if (doc && doc.config) doc = doc.config;
    const good = !!(doc && typeof doc === 'object' && doc.node && (doc.sta || doc.ap || doc.ip));
    if (good) imported = doc;
    importNote = good ? ['note info', 'backup_loaded'] : ['err', 'backup_bad_file'];
    await render();
  });
  const exportFile = run(status, async () => {
    const data = await api('POST', 'config/export', { password: password.value });
    password.value = '';
    const url = URL.createObjectURL(new Blob([JSON.stringify(data.config, null, 2)], { type: 'application/json' }));
    const link = el('a', { href: url, download: 'eh3d-' + (session.node_id || 'node') + '.json' });
    document.body.appendChild(link);
    link.click();
    link.remove();
    URL.revokeObjectURL(url);
  });
  return card(t('backup_title'), el('p', { class: 'muted' }, t('backup_note')), field(t('current_password'), password), button(t('backup_export'), exportFile), field(t('backup_import'), file), status);
}

async function networkPage() {
  const c = await readConfig();
  const admin = session.role === 'admin';
  const name = input('text', c.node.name);
  const uplink = select(session.ethernet ? [['ethernet', t('cable')], ['wifi', 'Wi-Fi']] : [['wifi', 'Wi-Fi']], c.uplink);
  const [staLabel, staOn] = check(t('join_wifi'), c.sta.enabled);
  const ssid = input('text', c.sta.ssid, { list: 'networks' });
  const password = input('password', c.sta.password, { placeholder: c.sta.password_set ? t('unchanged') : '', autocomplete: 'off' });
  const found = el('datalist', { id: 'networks' });
  const scanStatus = el('p', { class: 'hint' });
  const scan = run(scanStatus, async () => {
    const list = (await api('GET', 'wifi/scan')).networks;
    found.replaceChildren(...list.map((w) => el('option', { value: w.ssid }, w.rssi + ' dBm, ' + w.security)));
    return list.map((w) => w.ssid + ' (' + w.rssi + ' dBm)').join(', ') || '-';
  });
  const [apLabel, apOn] = check(t('own_network'), c.ap.enabled);
  const apName = input('text', c.ap.ssid);
  const apPassword = input('password', c.ap.password, { placeholder: c.ap.password_set ? t('unchanged') : '', autocomplete: 'off' });
  const [dhcpLabel, dhcp] = check('DHCP', c.ip.dhcp);
  const address = input('text', c.ip.address);
  const netmask = input('text', c.ip.netmask);
  const gateway = input('text', c.ip.gateway);
  const dns = input('text', c.ip.dns1);
  const status = el('p', { class: 'hint' });
  const save = run(status, async () => {
    const sta = { enabled: staOn.checked, ssid: ssid.value };
    if (password.value) sta.password = password.value;
    const ap = { enabled: apOn.checked, ssid: apName.value };
    if (apPassword.value) ap.password = apPassword.value;
    const answer = await api('PUT', 'config', { node: { name: name.value }, uplink: uplink.value, sta, ap, ip: { dhcp: dhcp.checked, address: address.value, netmask: netmask.value, gateway: gateway.value, dns1: dns.value } });
    if (imported) for (const part of ['uplink', 'sta', 'ap', 'ip']) delete imported[part];
    return answer.restart_required ? t('saved_restart') : t('saved');
  });
  const cards = el('div', { class: 'grid' },
    card(t('node'), field(t('name'), name), field(t('way_in'), uplink)),
    card('Wi-Fi', staLabel, field(t('wifi_name'), ssid), field(t('wifi_password'), password), found, admin ? button(t('search_networks'), scan) : null, scanStatus),
    card(t('access_point'), apLabel, field(t('wifi_name'), apName), field(t('wifi_password'), apPassword)),
    card(t('address'), dhcpLabel, field(t('address'), address), field(t('netmask'), netmask), field(t('gateway'), gateway), field('DNS', dns)));
  return [cards, admin ? el('div', { class: 'actions' }, button(t('save'), save, 'primary'), status) : el('p', { class: 'note' }, t('read_only'))];
}

async function usersPage() {
  const current = input('password', '', { autocomplete: 'current-password' });
  const next = input('password', '', { autocomplete: 'new-password' });
  const status = el('p', { class: 'hint' });
  const cards = [card(t('my_password'), field(t('current_password'), current), field(t('new_password'), next),
    button(t('save'), run(status, async () => { await api('PUT', 'account', { current: current.value, password: next.value }); await refresh(); }), 'primary'), status)];
  if (session.role === 'admin') {
    const users = await api('GET', 'users');
    const name = input('text', '');
    const password = input('password', '', { autocomplete: 'new-password' });
    const role = select([['viewer', t('viewer')], ['admin', t('admin')]], 'viewer');
    const listStatus = el('p', { class: 'hint' });
    cards.push(card(t('users'),
      el('table', null, el('tbody', null, users.map((u) => el('tr', null, el('td', null, u.name), el('td', null, u.role === 'admin' ? t('admin') : t('viewer')),
        el('td', null, button(t('remove'), run(listStatus, async () => { await api('DELETE', 'users/' + encodeURIComponent(u.name)); await render(); }), 'danger')))))),
      field(t('user'), name), field(t('password'), password), field(t('role'), role),
      button(t('add'), run(listStatus, async () => { await api('POST', 'users', { name: name.value, password: password.value, role: role.value }); await render(); })), listStatus));
  }
  return [el('div', { class: 'grid' }, cards)];
}

async function systemPage() {
  const admin = session.role === 'admin';
  const pre = el('pre', { class: 'log' });
  logFrom = 0;
  const readLog = async () => {
    const data = await api('GET', 'log?from=' + logFrom);
    logFrom = data.next;
    pre.textContent = (pre.textContent + data.text).slice(-20000);
  };
  await readLog();
  logTimer = setInterval(() => readLog().catch(() => {}), 3000);
  const status = el('p', { class: 'hint' });
  const cards = [card(t('log'), pre)];
  if (admin) {
    const confirmText = input('text', '', { placeholder: 'RESET', autocomplete: 'off' });
    cards.push(await machineCard());
    cards.push(updateCard());
    cards.push(backupCard());
    cards.push(card(t('maintenance'),
      button(t('set_clock'), run(status, async () => { await api('POST', 'time', { epoch: Math.floor(Date.now() / 1000) }); })),
      button(t('restart'), run(status, async () => { await api('POST', 'reboot'); return t('restarting'); })),
      field(t('factory_reset_help'), confirmText),
      button(t('factory_reset'), run(status, async () => { await api('POST', 'factory-reset', { confirm: confirmText.value }); return t('restarting'); }), 'danger'),
      status));
  }
  return [el('div', { class: 'grid wide' }, cards)];
}

// The machine part: off until an administrator switches it on; its settings are the lines of the settings file plus the pins.
async function machineCard() {
  const m = (await readConfig()).machine || { enabled: false, config: '', token_set: false };
  const [onLabel, on] = check(t('machine_enabled'), m.enabled);
  const token = input('password', m.token, { placeholder: m.token_set ? t('unchanged') : '', autocomplete: 'off' });
  const config = el('textarea', { rows: '12', spellcheck: 'false' });
  config.value = m.config;
  const status = el('p', { class: 'hint' });
  const save = run(status, async () => {
    const machine = { enabled: on.checked, config: config.value };
    if (token.value) machine.token = token.value;
    const answer = await api('PUT', 'config', { machine });
    if (imported) delete imported.machine;
    return answer.restart_required ? t('saved_restart') : t('saved');
  });
  return card(t('machine_title'), el('p', { class: 'muted' }, t('machine_help')), onLabel, field(t('machine_token'), token), field(t('machine_config'), config), button(t('save'), save, 'primary'), status);
}

// The firmware update: the signature of the release is sent first, then the image itself.
function updateCard() {
  const image = el('input', { type: 'file', accept: '.bin' });
  const signature = el('input', { type: 'file', accept: '.sig' });
  const status = el('p', { class: 'hint' });
  const send = async (route, body) => {
    const response = await fetch('/api/v1/' + route, { method: 'POST', headers: { 'X-Requested-With': 'eh3d', 'Content-Type': 'application/octet-stream' }, credentials: 'same-origin', body });
    const data = await response.json().catch(() => ({}));
    if (!response.ok) { const error = new Error(data.error || String(response.status)); error.data = data; throw error; }
  };
  return card(t('update_title'), el('p', { class: 'muted' }, t('update_help')), field(t('update_image'), image), field(t('update_signature'), signature),
    button(t('update_install'), run(status, async () => {
      if (!image.files[0]) throw new Error('not_firmware');
      if (!signature.files[0]) throw new Error('upload_no_signature');
      await send('ota/signature', signature.files[0]);
      await send('ota', image.files[0]);
      return t('restarting');
    }), 'primary'), status);
}

const PAGES = { overview: overviewPage, network: networkPage, users: usersPage, system: systemPage };

async function render() {
  clearInterval(logTimer);
  document.documentElement.lang = lang;
  if (session.setup) return setupView();
  if (!session.authenticated) return loginView();
  const main = el('main', null);
  const nav = el('nav', { class: 'nav' }, Object.keys(PAGES).map((id) => el('button', { type: 'button', class: id === view ? 'active' : '', onclick: () => { view = id; render(); } }, t('nav_' + id))));
  const side = el('aside', { class: 'side' }, el('div', { class: 'brand' }, el('span', { class: 'brand-mark' }, 'EH3D'), el('div', null, el('strong', null, 'pnp-feeder'), el('small', null, session.node_id))),
    nav, el('div', { class: 'side-foot' }, el('span', { class: 'who' }, session.user), langSelect(), button(t('logout'), async () => { await api('POST', 'logout'); await refresh(); })));
  app.replaceChildren(el('div', { class: 'shell' }, side, main));
  try { main.replaceChildren(el('div', { class: 'page-head' }, el('h1', null, t('nav_' + view))), ...(await PAGES[view]())); }
  catch (error) { main.replaceChildren(el('p', { class: 'note bad' }, explain(error))); }
}

async function refresh() {
  try { session = await api('GET', 'session'); }
  catch (error) { app.replaceChildren(el('p', { class: 'note bad' }, explain(error))); return; }
  if (!localStorage.getItem('eh3d-lang') && LANGS.includes(session.language)) lang = session.language;
  await render();
}

refresh();
