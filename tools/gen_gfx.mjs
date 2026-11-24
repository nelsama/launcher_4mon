// Genera src/gfx.c: fuente, logo, marcos, barra y sprites del menu.
// Uso (desde la raiz): node tools/gen_gfx.mjs [ruta a font_data.vhd]
import fs from 'fs';

const vhd = process.argv[2] || 'D:/Proyectos/fpga-6502-16k/src/hdmi/font_data.vhd';
const font = [];
for (const m of fs.readFileSync(vhd, 'utf8').matchAll(/(\d+) => "0" & x"([0-9A-F]{2})"/g))
  font[+m[1]] = parseInt(m[2], 16);

// Imagen indexada (0-3) -> planos por tile, recorridos por filas
function tiles(w, h, px) {
  const p0 = [], p1 = [];
  for (let ty = 0; ty < h; ty += 8) for (let tx = 0; tx < w; tx += 8)
    for (let y = 0; y < 8; y++) {
      let a = 0, b = 0;
      for (let x = 0; x < 8; x++) {
        const c = px(tx + x, ty + y);
        a = a << 1 | c & 1; b = b << 1 | c >> 1;
      }
      p0.push(a); p1.push(b);
    }
  return [p0, p1];
}

// --- Logo: 8 letras de 24x24 como trazos redondeados ---
const L = {
  L: [[3,3,3,18,17,18]],
  A: [[3,18,3,9,9,3,11,3,17,9,17,18], [3,13,17,13]],
  U: [[3,3,3,15,6,18,14,18,17,15,17,3]],
  N: [[3,18,3,3,17,18,17,3]],
  C: [[17,3,6,3,3,6,3,15,6,18,17,18]],
  H: [[3,3,3,18], [17,3,17,18], [3,11,17,11]],
  E: [[17,3,3,3,3,18,17,18], [3,11,14,11]],
  R: [[3,18,3,3,14,3,17,6,17,8,14,11,3,11], [10,11,17,18]],
};
function ink(ch, x, y) {
  for (const s of L[ch]) for (let i = 0; i + 3 < s.length; i += 2) {
    const [ax, ay, bx, by] = s.slice(i, i + 4);
    const dx = bx - ax, dy = by - ay;
    const t = Math.max(0, Math.min(1, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)));
    if (Math.hypot(x - ax - t * dx, y - ay - t * dy) <= 2.6) return true;
  }
  return false;
}
// Solo la mascara (1bpp): el degradado lo pone video_init() al cargarlo
const logo = tiles(192, 24, (x, y) => ink('LAUNCHER'[x / 24 | 0], x % 24, y) ? 1 : 0)[0];

// --- Marco redondeado: 3x3 tiles, se descarta el central ---
const fr = tiles(24, 24, (x, y) => {
  const r = 5, lo = 2.5, hi = 20.5;
  const qx = Math.max(lo + r - x, x - hi + r, 0), qy = Math.max(lo + r - y, y - hi + r, 0);
  const d = r - Math.hypot(qx, qy);
  return d < -0.5 ? 0 : d < 0.5 ? 3 : d < 1.5 ? 2 : 1;
});
fr[0].splice(32, 8);
fr[1].splice(32, 8);

// --- Barra: 5 tiles, 0/2/4/6/8 px llenos ---
const bar = tiles(40, 8, (x, y) => {
  const full = (x & 7) < (x >> 3) * 2;
  if (y === 0 || y === 7) return 1;
  if (full) return y < 3 ? 3 : 2;
  return y === 1 || y === 6 ? 2 : 1;
});

// --- Sprites: 0 y 1 estrellas, 2-5 chip de 16x16 ---
const star = ['........', '........', '........', '...1....', '........', '........', '........', '........'];
const star2 = ['........', '...1....', '...2....', '.12321..', '...2....', '...1....', '........', '........'];
const sp = [star, star2].map(s => tiles(8, 8, (x, y) => +s[y][x] || 0));
sp.push(tiles(16, 16, (x, y) => {
  if (x >= 2 && x <= 13 && y >= 1 && y <= 14) {
    if (x === 2 || y === 1) return 3;
    if (x === 13 || y === 14) return 2;
    return 1;
  }
  return y >= 2 && y <= 13 && (y - 2) % 4 < 2 && x > 0 && x < 15 ? 3 : 0;
}));
const spr = [sp.flatMap(s => s[0]), sp.flatMap(s => s[1])];

const arr = ([n, a]) => {
  let s = `const uint8_t ${n}[${a.length}] = {\n`;
  for (let i = 0; i < a.length; i += 16)
    s += '    ' + a.slice(i, i + 16).map(v => '0x' + v.toString(16).toUpperCase().padStart(2, '0')).join(',') +
      (i + 16 < a.length ? ',\n' : '\n');
  return s + '};\n';
};
fs.writeFileSync('src/gfx.c',
  '/* GENERADO por tools/gen_gfx.mjs: no editar a mano */\n#include "gfx.h"\n\n' +
  [['gfx_font', font.slice(0, 512)],
   ['gfx_logo', logo],
   ['gfx_ui0', [...fr[0], ...bar[0]]], ['gfx_ui1', [...fr[1], ...bar[1]]],
   ['gfx_spr0', spr[0]], ['gfx_spr1', spr[1]]].map(arr).join('\n'));
