const still = matchMedia('(prefers-reduced-motion: reduce)').matches;
async function wasm(b64) {
  const bytes = Uint8Array.from(atob(b64), c => c.charCodeAt(0));
  return (await WebAssembly.instantiate(bytes)).instance.exports;
}
/* calls f(seconds since the last call) while el is on screen */
function whileVisible(el, f) {
  let on = false, last = 0, id = 0;
  const tick = now => { f(Math.min(.1, (now - last) / 1000)); last = now; id = on ? requestAnimationFrame(tick) : 0; };
  new IntersectionObserver(e => {
    on = e[e.length - 1].isIntersecting;
    if (on && !id) { last = performance.now(); id = requestAnimationFrame(tick); }
  }).observe(el);
}
