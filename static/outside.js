/* the feed: the page holds the posts of the last build, this fetches newer ones */
const feed = $('feed');
fetch(feed.dataset.api).then(r => r.ok ? r.json() : Promise.reject(r.status)).then(all => {
  const list = all.filter(s => s.visibility === 'public' && !s.sensitive).slice(0, 5);
  if (!list.length) return;
  $('posts').replaceChildren(...list.map(s => {
    const doc = new DOMParser().parseFromString(s.content, 'text/html');   /* never put in the page, only read */
    doc.querySelectorAll('.invisible').forEach(e => e.remove());
    doc.querySelectorAll('p, br').forEach(e => e.after(' '));
    let text = doc.body.textContent.replace(/\s+/g, ' ').trim().replace(/( ?#\S+)+$/, '');
    if (text.length > 280) text = text.slice(0, 280).replace(/ \S*$/, '…');
    const li = document.createElement('li'), p = document.createElement('p'), m = document.createElement('p'), a = document.createElement('a');
    p.textContent = text; m.className = 'meta'; a.textContent = s.created_at.slice(0, 10);
    if (/^https:\/\//.test(s.url)) a.href = s.url;
    m.append(a); li.append(p, m); return li;
  }));
}).catch(() => {});   /* offline or blocked: the built-in posts stay */

/* the mailbox */
const form = $('form'), say = t => $('f-state').textContent = t;
form.addEventListener('submit', async e => {
  e.preventDefault();
  if (form.elements.botcheck.checked) return;
  if (!form.dataset.key) { say('The mailbox is not connected yet, so nothing was sent.'); return; }
  $('f-send').disabled = true; say('Sending…');
  try {
    const {name, email, message} = form.elements;
    const r = await fetch('https://api.web3forms.com/submit', {
      method: 'POST', headers: {'Content-Type': 'application/json', Accept: 'application/json'},
      body: JSON.stringify({access_key: form.dataset.key, subject: 'Message from your website', name: name.value, email: email.value, message: message.value}),
    });
    const a = await r.json().catch(() => ({}));
    if (!r.ok || !a.success) throw 0;
    form.reset(); say('Thank you, your message has been sent.');
  } catch { say('That did not work. Your text is still here, so please try again in a moment.'); }
  $('f-send').disabled = false;
});
