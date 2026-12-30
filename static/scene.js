const $ = id => document.getElementById(id), NS = 'http://www.w3.org/2000/svg';
const add = (p, n, a) => { const e = document.createElementNS(NS, n); for (const k in a) e.setAttribute(k, a[k]); return p.appendChild(e); };
const mix = (a, b, u) => `rgb(${a.map((v, i) => Math.round(v + (b[i] - v) * u))})`;
const scene = $('scene'), stage = $('stage'), cv = $('field'), cx = cv.getContext('2d'), house = $('house');
const rooms = [...house.querySelectorAll('.room:not(.post)')], secs = [...document.querySelectorAll('main>section')];

/* the drawing: stars, LED cube, smoke, radiators */
for (let i = 0; i < 70; i++) {
  const x = (i * 197.3) % 640 - 40, y = (i * 83.7) % 230 - 20;
  if (y < 48 + Math.abs(x - 300) * .686) add($('stars'), 'circle', {cx: x, cy: y, r: 1 + i % 3 * .4});
}
for (let i = 0; i < 27; i++) add(house.querySelector('.leds'), 'circle', {cx: 336 + i % 9 * 9 + (i / 9 | 0) * 4, cy: 226 - (i / 9 | 0) * 11, r: 2.4});
const puffs = [0, 1, 2, 3].map(() => add($('smoke'), 'circle', {}));
const radAt = {0: [286, 211], 1: [150, 356], 2: [454, 356], 3: [212, 501], 4: [391, 501], 5: [496, 501]}, rads = {};
for (const r in radAt) { rads[r] = add($('rads'), 'g', {transform: `translate(${radAt[r]})`}); for (let i = 0; i < 5; i++) add(rads[r], 'rect', {x: i * 5.6, y: 0, width: 4, height: 21, rx: 2}); }

/* headings heat the air around them, word by word */
for (const h of document.querySelectorAll('h2')) {
  const words = h.textContent.trim().split(/\s+/); h.textContent = '';
  words.forEach((w, i) => { const s = document.createElement('span'); s.textContent = w; if (i) h.append(' '); h.append(s); });
}
const outside = house.querySelector('.post');
const one = t => t.toFixed(1).replace('.', document.documentElement.lang === 'en' ? '.' : ',');   /* one decimal */
const letters = [...document.querySelectorAll('h1, h2')];

wasm(WASM).then(async m => {
  await document.fonts.ready;
  const S = m.scale(), ink = document.createElement('canvas').getContext('2d', {willReadFrequently: true});
  let W, H, gw, gh, box, img, holes = [], t = 0, tool = 0, at = null, last = null, down = false, moved = false, held = false, inked = '', idle = 0, slow = .016, now = null, odd = false;
  const bytes = p => new Uint8Array(m.memory.buffer, p, gw * gh);

  /* the house as the solver sees it: walls, rooms, radiators, ground */
  function build() {
    box = stage.getBoundingClientRect(); W = box.width; H = box.height;
    const q = Math.max(W / m.max_w(), H / m.max_h(), 3);
    gw = Math.floor(W / q); gh = Math.floor(H / q);
    m.resize(gw, gh); cv.width = gw * S; cv.height = gh * S; ink.canvas.width = gw; ink.canvas.height = gh;
    img = new ImageData(new Uint8ClampedArray(m.memory.buffer, m.pixel_ptr(), gw * S * gh * S * 4), gw * S, gh * S);
    const M = house.getScreenCTM().inverse(), kind = bytes(m.kind_ptr()), rad = bytes(m.rad_ptr());
    const paths = rooms.map(g => { const e = g.querySelector('.wall'), a = k => +e.getAttribute(k), p = new Path2D(e.getAttribute('d') || undefined); if (a('width')) p.rect(a('x'), a('y'), a('width'), a('height')); return p; });
    ink.setTransform(1, 0, 0, 1, 0, 0); ink.lineWidth = Math.max(6, 2.3 * W / gw * M.a);
    for (let y = 0; y < gh; y++) for (let x = 0; x < gw; x++) {
      const i = y * gw + x, X = ((x + .5) / gw * W + box.left) * M.a + M.e, Y = ((y + .5) / gh * H + box.top) * M.d + M.f;
      kind[i] = Y > 529 ? 8 : 0; rad[i] = 0;
      if (X < 40 || X > 560 || Y < 55 || Y > 536) continue;
      if (paths.some(p => ink.isPointInStroke(p, X, Y))) { kind[i] = 7; continue; }
      const r = paths.findIndex(p => ink.isPointInPath(p, X, Y));
      if (r < 0) continue;
      kind[i] = r + 1;
      const a = radAt[r]; if (X > a[0] - 3 && X < a[0] + 30 && Y > a[1] - 2 && Y < a[1] + 25) rad[i] = 1;
    }
    m.build(); inked = ''; holes = []; $('gaps').textContent = ''; ignite();
    m.step(still ? 1800 : 500); paint();
  }

  /* put the headings, where they are now, into the field */
  function ignite() {
    box = stage.getBoundingClientRect();
    const seen = letters.filter(e => { const r = e.getBoundingClientRect(); return r.bottom > box.top && r.top < box.bottom && (innerWidth > 820 || e.tagName === 'H1'); });
    const key = seen.map(e => e.getBoundingClientRect().top - box.top | 0).join() + '|';
    if (key === inked) return false;
    inked = key;
    const glow = bytes(m.glow_ptr()), goal = bytes(m.goal_ptr());
    ink.setTransform(1, 0, 0, 1, 0, 0); ink.clearRect(0, 0, gw, gh); ink.setTransform(gw / W, 0, 0, gh / H, 0, 0);
    let split = 0;
    for (const e of seen) {
      const s = getComputedStyle(e);
      ink.font = `${s.fontWeight} ${s.fontSize} Figtree`; ink.letterSpacing = s.letterSpacing;
      for (const w of e.children) {
        const b = w.getBoundingClientRect(), f = ink.measureText(w.textContent);
        ink.fillText(w.textContent, b.left - box.left, b.top - box.top + (b.height + f.fontBoundingBoxAscent - f.fontBoundingBoxDescent) / 2);
      }
      if (e.tagName === 'H1') split = (e.getBoundingClientRect().bottom - box.top) / H * gh;
    }
    const a = ink.getImageData(0, 0, gw, gh).data;
    for (let i = 0; i < glow.length; i++) { glow[i] = a[i * 4 + 3]; goal[i] = i < split * gw ? 24 : 15; }
    if (now && now.dataset.r === '6') {   /* the lamp at the mailbox */
      const b = $('lamp').getBoundingClientRect(), X = (b.left + b.width / 2 - box.left) / W * gw | 0, Y = (b.top + b.height / 2 - box.top) / H * gh | 0;
      for (let y = Y - 2; y <= Y + 2; y++) for (let x = X - 2; x <= X + 2; x++) if (x >= 0 && x < gw && y >= 0 && y < gh) { glow[y * gw + x] = 255; goal[y * gw + x] = 30; }
    }
    return true;
  }

  function paint() {
    m.quiet(innerWidth > 820 ? gw * .47 : gw, Math.min(1, scrollY / innerHeight * 2.5));
    m.draw(); cx.putImageData(img, 0, 0);
    const h = m.get_hour(), s = m.sunshine(), day = h > 6.5 && h < 17.5, u = day ? (h - 6.5) / 11 : ((h - 17.5 + 24) % 24) / 13;
    rooms.forEach((g, i) => g.querySelector('.deg').textContent = one(m.room(i)) + '°');
    let q = 0; for (const r in rads) { const p = m.radiator(+r); q += p; rads[r].setAttribute('fill', mix([12, 32, 40], [255, 232, 180], p)); }
    $('orb').setAttribute('cx', 40 + u * 520); $('orb').setAttribute('cy', 112 - Math.sin(u * Math.PI) * 86);
    $('orb').setAttribute('fill', day ? '#ffc874' : '#e4ebe6'); $('orb').setAttribute('r', day ? 24 : 16);
    $('stars').style.opacity = .8 * (1 - Math.min(1, s * 4));
    puffs.forEach((p, i) => { const v = (t * .2 + i / 4) % 1; p.setAttribute('cx', 437 + Math.sin(v * 5 + i) * 7 + v * 26); p.setAttribute('cy', 84 - v * 70); p.setAttribute('r', 5 + v * 11); p.setAttribute('opacity', (1 - v) * Math.min(.45, q * .3)); });
    $('blades').setAttribute('transform', `rotate(${t * 90 % 360})`);
    if (!held) $('hour').value = h;
    $('clock').textContent = $('clock').dataset.say.replace('{1}', `${String(h | 0).padStart(2, '0')}:${String(h % 1 * 6 | 0)}0`).replace('{2}', one(m.outside()));
    $('temp').textContent = one(at ? m.temperature(...at) : m.temperature(gw * .75, gh * .5)) + ' °C';
  }

  /* cover the drawn wall where it has been opened */
  function gaps() {
    const M = house.getScreenCTM().inverse(), g = $('gaps'); g.textContent = '';
    const kind = bytes(m.kind_ptr()), c = W / gw * M.a;
    for (let y = 0; y < gh; y++) for (let x = 0; x < gw; x++) if (kind[y * gw + x] === 7 && m.is_open(x, y))
      add(g, 'rect', {x: (x / gw * W + box.left) * M.a + M.e, y: (y / gh * H + box.top) * M.d + M.f, width: c + .3, height: c + .3});
  }

  function touch(e) {
    if (e.target.closest('main, .strip, .lang, .mark')) { at = last = null; return; }
    box = stage.getBoundingClientRect();
    at = [(e.clientX - box.left) / W * gw, (e.clientY - box.top) / H * gh];
    const o = last || at, n = Math.ceil(Math.hypot(at[0] - o[0], at[1] - o[1])) || 1;
    if (down && tool > 1) { for (let i = 1; i <= n; i++) m.brush(o[0] + (at[0] - o[0]) * i / n, o[1] + (at[1] - o[1]) * i / n, tool === 3 ? 3.6 : 1.7, tool); gaps(); }
    if (last && n > 2) moved = true;
    last = at; idle = 0;
    if (still) { if (tool < 2) for (let i = 0; i < 8; i++) m.brush(at[0], at[1], 10, tool); m.step(40); paint(); }
  }
  scene.addEventListener('pointerdown', e => { down = true; moved = false; last = null; touch(e); });
  scene.addEventListener('pointermove', touch);
  addEventListener('pointerup', e => { down = false; if (e.pointerType !== 'mouse') at = last = null; });
  /* every click is a burst of heat or cold, and quick clicks add up */
  let pace = 0, before = 0;
  scene.addEventListener('click', e => {
    if (tool > 1 || moved || e.target.closest('main, .strip, .lang, .mark')) return;
    box = stage.getBoundingClientRect();
    const x = e.clientX - box.left, y = e.clientY - box.top;
    pace = Math.min(12, pace * Math.exp((before - e.timeStamp) / 900) + 1); before = e.timeStamp;
    m.burst(x / W * gw, y / H * gh, 9 + pace, (tool ? -1 : 1) * (3 + 1.3 * pace));
    if (still) { m.step(20); paint(); return; }
    const ring = document.createElement('i');
    ring.className = tool ? 'ring cold' : 'ring';
    ring.style.cssText = `left:${x}px;top:${y}px;--size:${(9 + pace) * 2.4 * W / gw}px`;
    ring.onanimationend = () => ring.remove();
    stage.append(ring);
  });
  addEventListener('pointercancel', () => { down = false; at = last = null; });
  scene.addEventListener('pointerleave', () => at = last = null);
  for (const i of [0, 1, 2, 3, 4]) $('t' + i).onclick = () => { tool = i; for (const j of [0, 1, 2, 3, 4]) $('t' + j).setAttribute('aria-pressed', i === j); };
  $('clear').onclick = build;

  /* the section you read is the room that is heated */
  function spy() {
    const y = innerHeight * (innerWidth > 820 ? .5 : .75); let s = secs[0];
    for (const x of secs) if (x.getBoundingClientRect().top < y) s = x;
    if (scrollY + innerHeight > document.documentElement.scrollHeight - 4) s = secs[secs.length - 1];
    if (now !== s) { now = s; m.choose(+s.dataset.r); inked = ''; $('lamp').style.opacity = s.dataset.r === '6' ? 1 : 0; }
  }
  let rest, opening;
  addEventListener('scroll', () => { spy(); if (still) { clearTimeout(rest); rest = setTimeout(() => { ignite(); m.step(900); paint(); }, 120); } }, {passive: true});
  for (const g of [...rooms, outside]) {
    const go = () => secs.find(s => s.dataset.r === g.dataset.r).scrollIntoView();
    /* one click opens the room's section, a series of clicks is meant for the air */
    g.addEventListener('click', e => { clearTimeout(opening); if (tool < 2 && !moved && e.detail < 2 && now.dataset.r !== g.dataset.r) opening = setTimeout(go, 380); });
    g.addEventListener('keydown', e => { if (e.key === 'Enter') go(); });
  }
  $('hour').addEventListener('input', e => { held = true; m.set_hour(+e.target.value); if (still) m.step(300); paint(); });
  $('hour').addEventListener('change', () => held = false);

  scene.classList.add('hot'); $('tools').hidden = $('clockrow').hidden = false;
  spy(); build();
  let wide = innerWidth, high = innerHeight;
  addEventListener('resize', () => { if (innerWidth !== wide || Math.abs(innerHeight - high) > 140) { wide = innerWidth; high = innerHeight; build(); } });
  if (!still) whileVisible(stage, dt => {
    t += dt; if (!held) m.set_hour((m.get_hour() + dt * .3) % 24);
    ignite(); idle += dt; if (at && tool < 2 && idle < 1.2) m.brush(at[0], at[1], 11, tool);
    m.step(Math.max(1, Math.min(14, Math.round(dt * 560))));
    /* a slow machine draws every other frame; the physics keeps its pace */
    slow += (dt - slow) * .05; odd = !odd; if (slow < .024 || odd) paint();
  });
});
