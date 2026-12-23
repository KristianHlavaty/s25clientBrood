const { createCanvas: C } = require("@napi-rs/canvas");
let seed;
function r() {
  return (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0) / 4294967296;
}
const range = (a, b) => a + (b - a) * r();
const pal = (s) => s.split(" ").map((h) => "#" + h);
const wood = pal("482c23 64402e 84533b a88059 c59d74 e1bf91"),
  ash = pal("513a36 735544 927557 b29372 d4b68b ead3ad"),
  wine = pal("532c2c 76372c 974b37 b76545 d68c5c eeb581"),
  ochre = pal("61382a 83512d a46c39 c58b4f dda967 f2d28c"),
  mauve = pal("503037 6b4142 865550 a87563 c0937d e0bda0"),
  red = pal("5f2920 843724 a84723 c96630 e68c40 ffbe74");
// Six habits share the original palette and anatomy. Reuse exactly the
// same geometry seed and rooted transform for all frames of one tree.
const habits = [
  // width, height, lean, branch spread, tip height, warmth
  [1, 1, 0, 1, 0, 0],
  [0.86, 1.18, -0.086, 0.86, -2, -6],
  [1.09, 0.86, 0.077, 1.04, 2, 6],
  [0.92, 1.07, 0.108, 0.97, -3, 3],
  [0.97, 0.93, -0.117, 0.93, 3, -4],
  [1.04, 1.13, 0.018, 0.89, 0, 8],
];
function tree(i, frame = 0, variant = 0) {
  const [width, height, lean, spread, tip, warmth] = habits[variant];
  // A short gust travels across the canopy, followed by a quiet interval.
  // Change endpoints only. No translation or distortion of the trunk.
  const gust = (lag) => {
    const phase = (frame * Math.PI) / 4 - lag;
    return (
      Math.max(0, Math.cos(phase)) ** 2 -
      0.18 * Math.max(0, Math.cos(phase - 1.6)) ** 2
    );
  };

  seed = 35853 + i * 27 + variant * 8731;
  const S = 4,
    c = C(64 * S, 64 * S),
    g = c.getContext("2d");
  g.scale(S, S);
  g.translate(30, 57);
  g.transform(width, 0, -lean, height, 0, 0);
  function egg(x, y, w, h, col, a = 0) {
    g.fillStyle = col;
    g.beginPath();
    g.ellipse(x, -y, w, h, -a, 0, Math.PI * 2);
    g.fill();
  }
  function branch(pts, w, end = 0, p = wood, shade = 0) {
    let l = pts.length / 2 - 1;
    for (let j = 0; j <= l * 12; j++) {
      let t = j / 12,
        k = Math.min(l - 1, Math.floor(t)),
        f = t - k;
      let get = (n, axis) => pts[Math.min(l, Math.max(0, n)) * 2 + axis];
      function interp(a) {
        let A = get(k - 1, a),
          B = get(k, a),
          D = get(k + 1, a),
          E = get(k + 2, a);
        return (
          B +
          0.5 *
            f *
            (D -
              A +
              f * (2 * A - 5 * B + 4 * D - E + f * (3 * (B - D) + E - A)))
        );
      }
      let x = interp(0),
        y = interp(1),
        z =
          (w + ((end - w) * t) / l) * (0.98 + 0.07 * Math.sin(j * 0.73)) + 0.09;
      let dx = get(k + 1, 0) - get(k, 0),
        dy = get(k + 1, 1) - get(k, 1),
        len = Math.hypot(dx, dy) || 1;
      let a = -dy / len,
        b = dx / len;
      if (a > b) {
        a = -a;
        b = -b;
      }
      for (let [off, m, tone] of [
        [0, 1, 0],
        [0.17, 0.81, 1],
        [0.37, 0.59, 2],
        [0.54, 0.35, 3],
        [0.65, 0.14, 4],
      ]) {
        egg(
          x + off * z * a,
          y + off * z * b,
          z * m,
          z * m,
          p[Math.min(5, Math.max(0, tone + shade + (r() < 0.12 ? 1 : 0)))],
        );
      }
    }
  }
  function bulb(x, y, w, h, p, rot = 0) {
    for (let [k, u, v] of [
      [0, 1, 0],
      [1, 0.9, 0.07],
      [2, 0.75, 0.19],
      [3, 0.54, 0.34],
      [4, 0.3, 0.49],
      [5, 0.13, 0.61],
    ])
      egg(x - w * v * 0.62, y + h * v, w * u, h * u, p[k], rot);
  }
  function twig(x, y, l, p) {
    branch([x, y, x + l * 0.4, y + 1, x + l, y + 3], 0.65, 0, p);
  }
  function trunk(h, d, p = wood, w = 3.5) {
    for (let j = 0; j < 7; j++) {
      let a = j * 0.94;
      branch(
        [0, 5, Math.cos(a) * 3, 1, Math.cos(a) * range(5, 9), Math.sin(a) * 2],
        1.7,
        0.05,
        p,
      );
    }
    branch([0, 0.6, -1, 6, d * 0.46, 12, d, h], w, 1.4, p);
    for (let j = -2; j < 3; j++)
      branch(
        [j * 1.6, 0, j - 1, 5, d * 0.46 + j * 0.8, 11, d + j * 0.55, h - 1],
        0.6,
        0.18,
        p,
        j < 0 ? 1 : 0,
      );
  }
  if (i === 0) {
    trunk(22, 2, ash);
    for (let n = 0; n < 11; n++) {
      let x = range(-16, 17),
        y = range(29, 37) - Math.abs(x) * 0.35;
      branch([1, 14, x * 0.6, y - 5, x, y], 1.7, 0.6, ash);
      for (let k = 0; k < 7; k++) {
        let a = x + range(-4, 4),
          b = y - range(10, 18);
        branch(
          [
            x,
            y,
            a,
            y + range(-1, 3),
            a + 1 + gust(n * 0.32),
            b + 3,
            a - 1 + 1.6 * gust(n * 0.32 + 0.35),
            b + gust(n * 0.32 + k * 0.16),
          ],
          range(0.45, 1.68),
          0,
          n % 3 ? ash : mauve,
          k % 3 === 0 ? 2 : 0,
        );
      }
    }
  }
  if (i === 1 || i === 8) {
    trunk(23, -2, wood, 4);
    let clusters =
      i === 1
        ? [
            [-13, 23],
            [-7, 30],
            [2, 32],
            [12, 26],
            [4, 23],
            [-5, 21],
          ]
        : [
            [-14, 23],
            [-9, 31],
            [0, 34],
            [12, 33],
            [16, 27],
            [4, 26],
            [-4, 22],
          ];
    for (let [x, y] of clusters) {
      branch([0, 8, x * 0.48, 15, x - 1, y], 2, 0.65);
      for (let k = 0; k < (i === 1 ? 17 : 96); k++) {
        let a = range(-6, 6),
          b = range(-3, 4) + k / (i === 1 ? 5 : 21) - Math.abs(a) * 0.38;
        if (k % 3 === 0) b += gust(0.1 * x + y * 0.05 + 0.23 * a) * 0.85;
        if (i === 1) {
          let z = range(1.2, 3.8);
          bulb(x + a, y + b, z, z * 0.92, k % 4 ? wine : ochre);
        } else {
          let p = k % 4 ? red : wood;
          egg(
            x + a,
            y + b,
            range(0.7, 2.1),
            range(0.4, 1),
            p[Math.min(5, Math.floor(k / 23 + r() * 2))],
            0.32,
          );
        }
      }
    }
  }
  if (i === 2 || i === 6) {
    let p = i === 2 ? wood : ash;
    trunk(18, 1, p);
    for (let [x, y] of [
      [-18, 24],
      [13, 26],
      [-7, 34],
      [4, 37],
      [17, 20],
      [-11, 18],
      [1, 27],
    ]) {
      let s = Math.sign(x);
      branch(
        [0, 9, x * 0.35, 14, x * 0.85, y - 9, x, y - 3, x - s * 3, y],
        2.55,
        i === 2 ? 0 : 1,
        p,
        1,
      );
      for (let j = 0; j < 4; j++) {
        let h = y - 4 - j * 2,
          X = x * (1 - 0.05 * j),
          a = X + range(3, 6) * (j % 2 ? -1 : 1),
          t = h + range(4, 8) + 0.78 * gust(x * 0.15 + j * 0.37);
        branch([X, h, a, h + 2, a + s, t], 1.36, i === 2 ? 0 : 0.85, p, 1);
        if (i === 6) bulb(a + s, t, 1.4, 1.9, wine);
        else twig(X, h, s * 3, red);
      }
    }
  }
  if (i === 3) {
    trunk(32, 3, ash, 4);
    for (let [x, y, w] of [
      [3, 34, 8],
      [-7, 27, 11],
      [8, 22, 10],
      [-5, 15, 7],
      [4, 11, 5],
    ]) {
      branch([1, y - 7, x, y - 3, x, y], 2, 2, ash);
      for (let k = 0; k < 7; k++) {
        let f = k / 7;
        egg(
          x - f * 2,
          y + f * 3,
          w * (1 - f * f),
          w * 0.34 * (1 - f * f),
          [wood[0], ash[3], ochre[4], wine[2], wine[3], wine[4], ochre[5]][k],
          x * 0.011 + 0.067 * gust(x * 0.19),
        );
      }
      for (let j = 0; j < 17; j++)
        egg(
          x + range(-w * 0.8, w * 0.6),
          y + range(0.4, 3),
          0.65,
          0.35,
          ochre[j % 5],
        );
    }
  }
  if (i === 4 || i === 7) {
    let p = i === 4 ? ochre : mauve;
    trunk(26, -1, wood, 3);
    for (let j = 0; j < 18; j++) {
      let x = (j % 2 ? 1 : -1) * range(5, i === 4 ? 21 : 15),
        h = range(32, 40) - Math.abs(x) * 0.18,
        b = i === 4 ? range(15, 26) : range(7, 18);
      if (j > 12) x *= 0.45;
      x *= spread;
      b = Math.max(i === 4 ? 12 : 7, b + tip * (j % 3 === 0 ? 0.6 : 1));
      const side = Math.sign(x);
      const lag = (x + 20) * 0.074 + (j % 3) * 0.35;
      const lift = gust(lag) * (j % 3 === 0 ? 1.95 : 0.86);
      const flick = gust(lag + 0.58) * (j % 4 === 0 ? 1.6 : 0.85);
      const bend = side * lift * 0.56;
      branch(
        [
          -1,
          24,
          x * 0.55,
          h,
          x,
          h - 5,
          x * 1.06 + bend,
          b + 5 + lift * 0.45,
          x * 1.2 + side * flick,
          b + lift,
        ],
        i === 4 ? 2.15 : 3.3,
        0,
        j % 3 ? p : wine,
        j % 4 == 0 ? 1 : 0,
      );
      branch(
        [
          -1,
          25,
          x * 0.55 - 1,
          h,
          x - 1,
          h - 5,
          x * 1.06 - 0.7 + bend,
          b + 5 + lift * 0.45,
        ],
        0.53,
        0,
        p,
        1,
      );
    }
    if (i === 4)
      for (let k = 0; k < 7; k++)
        bulb(range(-5, 4), range(19, 24), 1.5, 2.2, red);
  }
  if (i === 5) {
    trunk(18, 0);
    for (let [x, y, w] of [
      [-14, 27, 3],
      [12, 30, 4],
      [-6, 35, 4],
      [4, 38, 3],
      [1, 28, 5],
      [15, 20, 3],
      [-8, 21, 4],
      [6, 18, 3],
    ]) {
      branch([0, 11, x * 0.85, y - 9, x, y], 2, w, wine);
      egg(x, y, w + 1, w * 0.62, ochre[4]);
      egg(
        x + 0.4,
        y + 0.3,
        w * 0.8,
        w * (0.48 - 0.13 * gust(x * 0.19)),
        wood[0],
      );
      egg(x - 0.4, y - 0.6, w * 0.58, w * 0.18, red[2]);
    }
  }
  if (i === 9) {
    trunk(16, 0, ash, 4);
    bulb(0, 24, 7, 12, red);
    for (let s of [-1, 1])
      for (let j = 0; j < 5; j++) {
        let w = 16 - j * 2.7,
          h = range(31, 43) + gust(j * 0.66 + s) * 1.1;
        branch(
          [
            0,
            9,
            s * w * 0.75,
            18,
            s * w,
            28,
            s * (w - 4),
            h,
            s * (w - 7),
            h + 1,
          ],
          2.8,
          0,
          j % 2 ? ash : wood,
          1,
        );
        for (let k = 0; k < 4; k++) twig(s * w, 22 + k * 2, s * 3, wine);
      }
  }
  const out = C(64, 64),
    o = out.getContext("2d");
  o.imageSmoothingQuality = "high";
  o.drawImage(c, 0, 0, 64, 64);
  let z = o.getImageData(0, 0, 64, 64),
    D = z.data;
  for (let k = 0; k < D.length; k += 4) {
    // Consume the same noise samples for each coordinate in every pose.
    const texture = range(-17, 17) + (r() < 0.09 ? 28 : 0);
    let a = D[k + 3];
    if (a < 72) {
      D[k + 3] = 0;
      continue;
    }
    D[k + 3] = a < 130 ? 175 : 255;
    let n =
      texture +
      (D[k] * 0.4 + D[k + 1] * 0.6 - 102) * (i === 8 ? 0.21 : 0.5) +
      (i === 8 ? -7 : 4);
    for (let j = 0; j < 3; j++)
      D[k + j] = Math.round((D[k + j] + n + warmth * (1 - j * 0.65)) / 6) * 6;
  }
  o.putImageData(z, 0, 0);
  return out;
}
function pose(src, species, frame) {
  const tile = C(96, 88),
    g = tile.getContext("2d");
  g.translate(30, 68);
  if (species === 5) g.scale(0.72, 0.65);
  if (frame < 8) {
    g.drawImage(src, -30, -57);
  } else {
    if (frame <= 10) {
      const z = [0.32, 0.56, 0.78][frame - 8];
      g.scale(z, z);
    } else {
      let angle = [0.24, 0.62, 1.05, Math.PI / 2][frame - 11];
      g.scale(1, 1 - 0.38 * Math.sin(angle));
      g.rotate(angle);
    }
    g.drawImage(src, -30, -57);
  }
  return tile;
}
// Fixed 64px drawing space for the approved obsidian fan. Stages only
// remove material. Retain the same base point and mineral grain throughout.
function obsidian(state, mirrored) {
  const p = pal("191922 2a2634 41364a 60485a 91616a c38579 f6c397");
  const grain = new Float32Array(64 * 64);
  function draw(size) {
    let seed = 7311 + 3 * 113,
      r = () =>
        (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0) / 4294967296,
      R = (a, b) => a + (b - a) * r();
    let big = C(320, 320),
      g = big.getContext("2d");
    g.scale(5, 5);
    g.translate(30, 54);
    g.scale(1, -1);
    function poly(col, ...pts) {
      g.fillStyle = typeof col == "number" ? p[col] : col;
      g.beginPath();
      for (let [x, y] of pts) g.lineTo(x, y);
      g.closePath();
      g.fill();
    }
    function stroke(c, w, ...pts) {
      g.strokeStyle = typeof c == "number" ? p[c] : c;
      g.lineWidth = w;
      g.beginPath();
      for (let [x, y] of pts) g.lineTo(x, y);
      g.stroke();
    }
    function block(x, y, w, h, l = 0, k = 0) {
      g.save();
      g.translate(x, y);
      g.transform(w, 0, l, h, 0, 0);
      const a = [-1, 0.04],
        b = [-0.88, R(0.47, 0.79)],
        c = [R(-0.68, -0.18), 1],
        d = [R(0.08, 0.55), R(0.84, 1)],
        e = [0.91, R(0.42, 0.8)],
        f = [1, 0.08],
        u = [R(-0.5, 0.1), 0.57],
        v = [R(0.1, 0.45), 0.09],
        m = [-0.26, -0.08],
        q = [-0.67, 0.22];
      poly(0, a, b, c, d, e, f, v, m);
      poly(1, u, d, e, f, v);
      poly(2, u, v, m, q);
      poly(3, a, b, u, q);
      poly(4 + k, b, c, d, u);
      poly(3 + k, u, d, e);
      poly(2, e, f, [0.54, 0.22]);
      poly(5 + k, b, c, [u[0] - 0.06, u[1] + 0.09]);
      poly(4, a, b, q);
      poly(1, q, m, [u[0], 0.35]);
      poly(0, v, [0.48, 0.5], [0.4, 0.15]);
      if (h > 8) {
        poly(2, b, [-0.5, 0.52], [-0.62, 0.28]);
        poly(5, b, [-0.66, 0.47], [-0.72, 0.23]);
        poly(1, u, [-0.18, 0.32], [-0.3, 0.25]);
        poly(4, d, [0.57, 0.62], e);
      }
      g.restore();
    }
    function rubble(n, w = 20) {
      for (let j = 0; j < n; j++) {
        let x = R(-w, w),
          y = R(-3.8, 1) + 0.004 * x * x; // Consume the same samples even for rubble that has been removed.
        const visible = Math.abs(x) <= 7 + size * 2.7;
        g.globalAlpha = visible ? 1 : 0;
        block(x, y, R(0.7, 3.8), R(0.9, 4.6), R(-1, 1));
        g.globalAlpha = 1;
      }
    }
    function blade(x, y, w, h, l) {
      let a = [x - w, y],
        b = [x + w, y + 1],
        c = [x + l, y + h],
        d = [x + l * 0.55 - w * 0.51, y + h * 0.68],
        e = [x + l * 0.55 + w * 0.6, y + h * 0.65],
        v = [x + l * 0.61 - w * 0.21, y + h * 0.57];
      poly(0, a, d, c, e, b);
      poly(2, a, d, v, [x, y]);
      poly(4, d, c, v);
      poly(1, v, c, e, b);
      poly(3, e, b, [x + l * 0.46, y + h * 0.4]);
      poly(5, a, d, v);
      stroke(6, 0.65, a, d, c);
      stroke(4, 0.64, v, [x - 0.6, y + 3]);
    }
    rubble(14);
    // Back to front. The tall blades are broken away first. The last
    // extraction clears the short central blade and its remaining chips.
    const shards = [
      [2, -12, 1, 6, 19, -9],
      [3, 10, 1, 6, 26, 10],
      [5, -4, 1, 7, 41, -5],
      [4, 2, 0, 7, 33, 5],
      [1, -6, -1, 5, 18, -6],
      [3, 10, 0, 6, 15, 12],
      [0, 0, -2, 5, 14, 2],
    ];
    for (const [minimum, ...coords] of shards)
      if (size >= minimum) blade(...coords);
    rubble(26);
    let im = C(64, 64),
      o = im.getContext("2d");
    o.imageSmoothingQuality = "high";
    o.drawImage(big, 0, 0, 64, 64);
    let z = o.getImageData(0, 0, 64, 64),
      D = z.data;
    for (let j = 0; j < D.length; j += 4) {
      if (D[j + 3] < 45) {
        D[j + 3] = 0;
        continue;
      }
      if (size === 5) grain[j / 4] = R(-14, 14) + (r() < 0.095 ? R(12, 43) : 0);
      const n = grain[j / 4];
      for (let k = 0; k < 3; k++) D[j + k] += n;
    }
    o.putImageData(z, 0, 0);
    return im;
  }
  const full = draw(5);
  const tile = C(96, 88),
    ctx = tile.getContext("2d");
  ctx.translate(30, 68);
  if (mirrored) ctx.scale(-1, 1);
  ctx.drawImage(state === 5 ? full : draw(state), -30, -54);
  return tile;
}
function objectSprite(id) {
  if (id >= 516 && id <= 527) return obsidian(id % 6, id >= 522);
  seed = 5783 + id;
  const c = C(96 * 4, 88 * 4),
    g = c.getContext("2d");
  g.scale(4, 4);
  g.translate(30, 68);
  function oval(x, y, w, h, color, angle = 0) {
    g.fillStyle = color;
    g.beginPath();
    g.ellipse(x, -y, w, h, -angle, 0, Math.PI * 2);
    g.fill();
  }
  function reed(x, y, u, v, p, width) {
    let bend = range(-2, 2);
    for (let k = 0; k <= 14; k++) {
      let t = k / 14,
        l = x + (u - x) * t + bend * Math.sin(t * Math.PI),
        m = y + (v - y) * t + Math.sin(t * Math.PI) * 1.6,
        z = width * (1 - 0.82 * t);
      oval(l, m, z, z, p[0]);
      oval(l - 0.3 * z, m + 0.3 * z, z * 0.64, z * 0.63, p[k % 4 ? 3 : 4]);
    }
  }
  function stone(x, y, w, h) {
    // Fractured, slanting basalt plates. Warm light catches the broken
    // left rim, with dark glass faces and a few exposed seams.
    let p =
      id < 522
        ? pal("201922 32262c 503037 7c3930 ab5034 dc7850")
        : pal("21191e 392528 68302a 923b29 c55329 ed9456");
    const lean = range(-0.55, 0.65),
      tip = range(0.45, 0.94);
    function facet(pts, shade) {
      g.beginPath();
      for (const [a, b] of pts) g.lineTo(x + (a + b * lean) * w, -y - b * h);
      g.closePath();
      g.fillStyle = p[shade];
      g.fill();
    }
    const l = [-1, 0],
      m = [range(-0.3, 0.28), -0.06],
      r = [1, 0.02],
      u = [-0.76, tip],
      v = [range(-0.35, 0.24), 1],
      q = [0.69, range(0.54, 0.91)],
      k = [range(-0.22, 0.25), tip * 0.77];
    facet([l, u, v, q, r, m], 0);
    facet([l, u, k, m], 2);
    facet([u, v, q, k], 3);
    facet([k, q, r, m], 1);
    facet([u, v, k], 4);
    facet([l, u, [-0.54, tip * 0.83]], 3);
    facet([m, k, [0.12, 0.52]], 0);
    facet([k, q, [0.34, q[1] - 0.12]], 2);
    if (w > 4) {
      facet([u, v, [-0.35, 0.93]], 5);
      facet(
        [
          [-0.66, 0.25],
          [-0.44, 0.52],
          [-0.27, 0.46],
          [-0.47, 0.47],
        ],
        4,
      );
      for (let j = 0; j < 20; j++) {
        const t = range(0.07, 0.55),
          f = range(-0.64, 0.6);
        oval(
          x + w * (f + t * lean),
          y + h * t,
          0.52,
          0.33,
          p[f < 0 ? j % 4 : j % 3],
        );
      }
    }
  }
  if (id === 20 || id === 22) {
    for (let side of [-1, 1])
      for (let n = 0; n < 3; n++) {
        let x = side * range(6, 15),
          y = range(11, 23);
        reed(0, 5, x, y, wood, 1.6);
        reed(x * 0.8, y * 0.8, x * 1.3, y * 0.85, ash, 0.9);
      }
    reed(0, 0, id === 20 ? 4 : -3, 28, ash, 3);
  } else if (id === 531) {
    for (let j = 0; j < 9; j++)
      reed(0, 4, range(-8, 8), range(-2, 1), wood, 1.6);
    for (let j = -3; j < 4; j++) reed(j, 0, j * 0.9, 5, wood, 1);
    oval(0, 5, 4, 2.1, wood[1]);
    oval(-0.3, 5.4, 3.5, 1.7, ochre[4]);
    oval(0, 5.3, 2, 1, wood[2]);
  } else if (id < 505 || id === 511) {
    if (id === 511) {
      seed = 8731;
      const first = Math.floor(r() * 50000),
        second = Math.floor(r() * 50000);
      seed = second;
      stone(5, 1, 6, 13);
      seed = first;
      stone(-3, 0, 6, 9);
    }
    const span = id === 511 ? 1.14 : 1;
    for (let j = 0; j < 12; j++)
      stone(range(-9, 9) * span, range(-3, 1), range(1.6, 4), range(2, 6));
  } else if (id >= 532 && id <= 541) {
    const stage = (id - 532) % 5;
    // Match Winter's projected circle. Fixed roots and bends keep growth fades aligned.
    seed = id < 537 ? 161 : 234;
    const roots = Array.from({ length: 138 }, (_, k) => {
      const radius = Math.sqrt((k + 0.5) / 138);
      const angle = k * 2.39996323;
      return [
        20 * radius * Math.cos(angle) + range(-0.44, 0.44),
        9 * radius * Math.sin(angle) + range(-0.41, 0.41),
      ];
    }).sort((a, b) => b[1] - a[1]);
    const heads = id < 537
      ? pal("63361e 96532c bf7633 e2a247 f3c76e ffe6ac")
      : pal("592427 8c3626 ad4625 d2632b ef9247 ffc576");
    for (const [index, [x, y]] of roots.entries()) {
      oval(x, y, 1.76, 1.02, wood[1]);
      if (stage === 4) {
        oval(x, y + 0.5, 1.1, 0.45, ochre[3], 0.5);
        continue;
      }
      const u = x + range(-1.6, 1.6);
      const tip = y + range(1.7, 4.2) + stage * 2.55;
      reed(x, y, u, tip, ochre, 0.9);
      // Keep the same ears on the same stems without advancing the reed RNG.
      if (stage < 2) continue;
      const sample = (salt) =>
        (Math.imul((index + 1) * 131 + salt, 2654435761) >>> 0) / 4294967296;
      if (sample(2) < 0.18) continue;
      const tilt = (u - x) * 0.35;
      const shade = sample(7) > 0.68 ? 1 : 0;
      const ripe = stage === 3;
      const w = ripe ? 0.96 : 0.69, h = ripe ? 2.24 : 1.15;
      const p = ripe ? heads : ochre;
      oval(u, tip, w, h, p[1 + shade], tilt);
      oval(u - 0.14, tip + 0.32, w * 0.82, h * 0.83, p[(ripe ? 3 : 2) + shade], tilt);
      oval(u - 0.35, tip + (ripe ? 0.64 : 0.4), w * 0.4, h * 0.52, p[(ripe ? 4 : 3) + shade], tilt);
    }
  } else {
    const p = [wine, ochre, ash, mauve, wood][id % 5],
      size = id < 510 ? 6 : id < 516 ? 16 : range(7, 14);
    for (let j = 0; j < 26; j++) {
      let x = range(-10, 10),
        y = range(-2, 2),
        u = x * 1.3,
        v = y + range(0.4, 1) * size * (1 - Math.abs(x) * 0.04);
      reed(x * 0.7, y, u, v, p, range(0.5, 1.35));
      if (id % 4 === 0 || (id % 4 === 1 && j % 3 === 0)) {
        let w = id % 4 === 0 ? 1 : 2.6;
        oval(u, v, w, 1.55, wood[1]);
        oval(u - 0.2, v + 0.6, w, 0.95, red[3]);
        oval(u - 0.5, v + 1, w * 0.52, 0.5, ochre[5]);
      } else if (id % 4 === 3) oval(u, v, 1, 2, p[j % 5], -0.4);
    }
  }
  let out = C(96, 88),
    ctx = out.getContext("2d");
  ctx.imageSmoothingQuality = "high";
  ctx.drawImage(c, 0, 0, 96, 88);
  if (id < 505 || id === 511) {
    // Chip the broad, dark faces with fine flecks of reflected light.
    const chips = ctx.getImageData(0, 0, 96, 88),
      d = chips.data;
    for (let i = 0; i < d.length; i += 4) {
      if (!d[i + 3]) continue;
      const value = range(-12, 12) + (r() < 0.095 ? range(20, 48) : 0);
      for (let j = 0; j < 3; j++) d[i + j] += value;
    }
    ctx.putImageData(chips, 0, 0);
  }
  return out;
}
// E, H, A, B, F, D, G, I, J. The mushroom occupies the decorative slot.
const atlas = C(2880, 2552),
  ctx = atlas.getContext("2d");
let index = 0;
function place(im) {
  ctx.drawImage(im, (index % 30) * 96, Math.floor(index / 30) * 88);
  index++;
}
function placeTrees(variant) {
  [4, 7, 0, 1, 5, 3, 6, 8, 9].forEach((design, species) => {
    const source = tree(design, 0, variant);
    for (let i = 0; i < 15; i++) {
      const sprite = i > 0 && i < 8 ? tree(design, i, variant) : source;
      place(pose(sprite, species, i));
    }
  });
}
placeTrees(0);
for (let id = 500; id <= 559; id++)
  if (![528, 529, 530, 547, 548, 549].includes(id)) place(objectSprite(id));
for (let id of [20, 22]) place(objectSprite(id));
index = 195;
for (let variant = 1; variant < 6; variant++) placeTrees(variant);
process.stdout.write(atlas.toBuffer("image/png"));
