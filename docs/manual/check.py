"""Looks for layout faults in a built manual: blocks that overlap, run off the page or into the page number, links to
nowhere.   python docs/manual/check.py <output folder>      (needs Chrome or Edge)"""
import html
import json
import pathlib
import re
import subprocess
import sys

from build import BROWSERS

JS = r'''
document.fonts.ready.then(() => {
  const out = [];
  document.querySelectorAll('.page').forEach((p, i) => {
    const P = p.getBoundingClientRect(), n = i + 1, cover = !p.querySelector('.folio');
    const say = (m, e) => out.push(n + ': ' + m + ' | ' + (e.innerText || e.className || e.tagName).toString().trim().slice(0, 60).replace(/\s+/g, ' '));
    const text = [...p.querySelectorAll(':scope > .abs')].filter(e => !/^(Print this one|A parameter lock)/.test(e.innerText)).map(e => {          // each block's real extent: its text and pictures
      const r = {l: 1e9, t: 1e9, r: -1e9, b: -1e9, e};
      e.querySelectorAll('p,h1,h2,li,span,b,svg,kbd,a,div').forEach(c => { if (c.closest('.zone')) return; const q = c.getBoundingClientRect(); if (!q.width || !q.height) return;
        if (c.tagName === 'DIV' && !c.className && !c.style.border && c.children.length) return;
        r.l = Math.min(r.l, q.left - P.left); r.t = Math.min(r.t, q.top - P.top); r.r = Math.max(r.r, q.right - P.left); r.b = Math.max(r.b, q.bottom - P.top); });
      return r; }).filter(r => r.r > 0);
    if (cover) return;
    text.forEach((a, x) => {
      if (a.b > 716) say('low ' + Math.round(a.b), a.e);
      if (a.r > 1080) say('wide ' + Math.round(a.r), a.e);
      text.slice(x + 1).forEach(b => { const w = Math.min(a.r, b.r) - Math.max(a.l, b.l), h = Math.min(a.b, b.b) - Math.max(a.t, b.t);
        if (w > 3 && h > 2) say('overlap ' + Math.round(w) + 'x' + Math.round(h), b.e); });
    });
    p.querySelectorAll('span,p,h2,b,kbd').forEach(e => { if (e.scrollWidth > e.clientWidth + 2 && getComputedStyle(e).display !== 'inline') say('cut', e); });
    const most = Math.max(...text.map(a => a.b));
    if (most < 600 && !p.classList.contains('full')) say('empty below ' + Math.round(most), text[0].e);
  });
  document.querySelectorAll('a[href^="#"]').forEach(a => { if (!document.querySelector(a.getAttribute('href'))) out.push('dead link ' + a.getAttribute('href') + ' ' + a.innerText); });
  document.documentElement.setAttribute('data-report', JSON.stringify(out));
});
'''

if __name__ == '__main__':
    out = pathlib.Path(sys.argv[1])
    page = out / 'check.html'
    page.write_text((out / 'manual.html').read_text('utf-8') + f'<script>{JS}</script>', 'utf-8')
    exe = next(e for e in BROWSERS if pathlib.Path(e).exists())
    dom = subprocess.run([exe, '--headless=new', '--disable-gpu', '--window-size=1200,900', '--virtual-time-budget=15000', '--dump-dom', page.resolve().as_uri()],
                         capture_output=True, text=True, encoding='utf-8', errors='replace').stdout
    page.unlink()
    m = re.search(r'data-report="([^"]*)"', dom)
    report = json.loads(html.unescape(m.group(1))) if m else ['no report: the page did not load']
    print('\n'.join(report) or 'no faults')
    sys.exit(1 if report else 0)
