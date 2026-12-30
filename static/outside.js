/* The panel holds the posts of the last build. When it comes near, this fetches newer
 * ones and the replies, in copies of the same markup. Text from elsewhere only ever
 * goes in as text, never as HTML. */
const feed = $('feed'), api = `https://${feed.dataset.host}/api/v1/`, web = u => /^https:\/\//.test(u || '') ? u : '';
const get = path => fetch(api + path).then(r => r.ok ? r.json() : Promise.reject(r.status));
const tell = e => { const t = e.querySelector('time'), d = new Date(t.dateTime); if (+d) t.textContent = d.toLocaleDateString(document.documentElement.lang, {day: 'numeric', month: 'short', year: 'numeric'}); };
const make = (tag, text, cls) => { const e = document.createElement(tag); e.textContent = text; if (cls) e.className = cls; return e; };
const words = (to, text) => { for (const w of text.split(/(\s+)/)) {
  if (/^https:\/\/\S/.test(w)) { const a = make('a', w.length > 38 ? w.slice(8, 38) + '…' : w.slice(8)); a.href = w; to.append(a); }
  else to.append(/^[#@]\S/.test(w) ? make('span', w, 'tag') : w);
} };
const card = s => {
  const e = $('post').content.firstElementChild.cloneNode(true), q = c => e.querySelector(c), pic = s.media_attachments[0];
  q('.face').src = web(s.account.avatar_static);
  q('.who-name').textContent = (s.account.display_name || s.account.username).replace(/:\w+:/g, '').trim();
  q('.handle').textContent = '@' + s.account.acct;
  q('.when').href = web(s.url); q('time').dateTime = s.created_at; tell(e);
  const doc = new DOMParser().parseFromString(s.content, 'text/html'), said = q('.said');
  const all = [...doc.querySelectorAll('p')], last = all.at(-1);
  if (last && /^(\s*#\S+)+\s*$/.test(last.textContent)) { q('.chips').append(...last.textContent.trim().split(/\s+/).map(t => make('span', t))); all.pop(); }
  said.lang = s.language || ''; said.replaceChildren();
  for (const p of all) {
    p.querySelectorAll('br').forEach(b => b.replaceWith('\n'));
    const to = make('p', '');
    p.textContent.split('\n').forEach((l, i) => { if (i) to.append(make('br', '')); words(to, l); });
    said.append(to);
  }
  if (pic && web(pic.preview_url)) {
    const m = q('.media'), i = m.querySelector('img'), z = pic.meta?.small || {};
    m.hidden = false; m.href = web(s.url); m.classList.add(pic.type === 'gifv' ? 'gifv' : pic.type === 'video' ? 'video' : 'image');
    if (z.width) i.width = z.width, i.height = z.height;
    i.alt = pic.description || ''; i.src = pic.preview_url;
  }
  for (const [c, n] of [['replies', s.replies_count], ['boosts', s.reblogs_count], ['likes', s.favourites_count]]) q(`.${c} b`).textContent = n;
  return e;
};
/* public replies by others, and the answers to those; a thread of my own posts is not a reply */
const thread = async (s, e) => {
  const all = (await get(`statuses/${s.id}/context`)).descendants, seen = new Set(), list = [];
  for (const r of all) {
    const first = r.in_reply_to_id === s.id;
    if (!(first ? r.account.id !== feed.dataset.id : seen.has(r.in_reply_to_id))) continue;
    if (r.visibility !== 'public' || r.sensitive || r.account.noindex) continue;
    seen.add(r.id); list.push(r);
  }
  e.querySelector('.thread').append(...list.slice(0, 4).map(card));
  if (list.length > 4) { const a = make('a', feed.dataset.more, 'more'); a.href = web(s.url); e.querySelector('.thread').append(a); }
};
document.querySelectorAll('#posts .post').forEach(e => tell(e));
new IntersectionObserver((seen, io) => {
  if (!seen.some(x => x.isIntersecting)) return;
  io.disconnect();
  get(`accounts/${feed.dataset.id}/statuses?limit=20&exclude_replies=true&exclude_reblogs=true`).then(all => {
    const list = all.filter(s => s.visibility === 'public' && !s.sensitive).slice(0, 3), cards = list.map(card);
    if (!list.length) return;
    $('posts').replaceChildren(...cards);
    list.forEach((s, i) => { if (s.replies_count) thread(s, cards[i]).catch(() => {}); });
  }).catch(() => {});   /* offline or blocked: the built-in posts stay */
}, {rootMargin: '1200px'}).observe(feed);

/* the mailbox */
const form = $('form'), say = t => $('f-state').textContent = t;
form.addEventListener('submit', async e => {
  e.preventDefault();
  if (form.elements.botcheck.checked) return;
  if (!form.dataset.key) { say(form.dataset.noKey); return; }
  $('f-send').disabled = true; say(form.dataset.sending);
  try {
    const {name, email, message} = form.elements;
    const r = await fetch('https://api.web3forms.com/submit', {
      method: 'POST', headers: {'Content-Type': 'application/json', Accept: 'application/json'},
      body: JSON.stringify({access_key: form.dataset.key, subject: 'Message from your website', name: name.value, email: email.value, message: message.value}),
    });
    const a = await r.json().catch(() => ({}));
    if (!r.ok || !a.success) throw 0;
    form.reset(); say(form.dataset.sent);
  } catch { say(form.dataset.failed); }
  $('f-send').disabled = false;
});
