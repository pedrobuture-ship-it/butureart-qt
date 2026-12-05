import fs from "node:fs";
import path from "node:path";
// Lucide: `npm i lucide-react` em qualquer pasta e aponte LUCIDE_DIR para .../node_modules/lucide-react/dist/esm/icons
const dir = process.env.LUCIDE_DIR ?? new URL("../node_modules/lucide-react/dist/esm/icons", import.meta.url).pathname;
const names = "ArrowDown ArrowUp Bone Boxes Brush ChevronDown ChevronRight ChevronsLeft ChevronsRight ChevronsUpDown Clapperboard Clock Copy Crosshair Eraser Eye EyeOff FilePlus2 Film FlipHorizontal2 Folder FolderOpen FolderTree Grid2x2X Grid3x3 Hand House Lasso Layers Layers2 Link2 Lock Map Maximize2 Monitor Moon Move3d PaintBucket Palette PanelBottom PanelLeft PanelRight Pause Pencil PenLine PenTool PersonStanding Pipette Play Plus Redo2 Repeat RotateCcw Save Scissors Search Settings2 ShieldAlert SkipBack SkipForward SlidersHorizontal Square SquareDashed Stamp Sun Trash2 Undo2 Unlock Upload User Wand2 Waypoints X ZoomIn ZoomOut Image Check Minus BoxSelect RotateCw FlipVertical2 Scaling".split(" ");
const kebab = (n) => n.replace(/([a-z])([A-Z0-9])/g, "$1-$2").replace(/([0-9])([A-Z])/g, "$1-$2").toLowerCase();
const out = {};
const missing = [];
const f = (n) => +(+n).toFixed(3);
// Vários caminhos viram um só: um "m" relativo no começo de um deles passaria a ser relativo ao fim do anterior.
function absStart(d) {
  const m = d.trim().match(/^m\s*(-?\d*\.?\d+)[\s,]*(-?\d*\.?\d+)(.*)$/s);
  if (!m) return d.trim();
  const rest = m[3].trim();
  return `M${m[1]} ${m[2]}` + (rest ? (/^[-\d.]/.test(rest) ? "l" + rest : rest) : "");
}
function shape(tag, a) {
  switch (tag) {
    case "path": return a.d;
    case "circle": return `M${f(a.cx - a.r)} ${a.cy}a${a.r} ${a.r} 0 1 0 ${f(a.r * 2)} 0a${a.r} ${a.r} 0 1 0 ${f(-a.r * 2)} 0`;
    case "ellipse": return `M${f(a.cx - a.rx)} ${a.cy}a${a.rx} ${a.ry} 0 1 0 ${f(a.rx * 2)} 0a${a.rx} ${a.ry} 0 1 0 ${f(-a.rx * 2)} 0`;
    case "line": return `M${a.x1} ${a.y1}L${a.x2} ${a.y2}`;
    case "polyline": return "M" + a.points.trim().replace(/\s+/g, " L");
    case "polygon": return "M" + a.points.trim().replace(/\s+/g, " L") + "Z";
    case "rect": {
      const x = +a.x || 0, y = +a.y || 0, w = +a.width, h = +a.height, r = Math.min(+(a.rx ?? a.ry ?? 0), w / 2, h / 2);
      if (!r) return `M${x} ${y}h${w}v${h}h${-w}Z`;
      return `M${x + r} ${y}h${w - 2 * r}a${r} ${r} 0 0 1 ${r} ${r}v${h - 2 * r}a${r} ${r} 0 0 1 ${-r} ${r}h${-(w - 2 * r)}a${r} ${r} 0 0 1 ${-r} ${-r}v${-(h - 2 * r)}a${r} ${r} 0 0 1 ${r} ${-r}Z`;
    }
  }
  return null;
}
for (const n of names) {
  const ov = {Grid2x2X: "grid-2x2-x", Grid3x3: "grid-3x3"};
  const cands = [ov[n] ?? "",kebab(n), kebab(n).replace(/-(\d)/, "-$1"), kebab(n).replace("layers2", "layers-2")];
  let file = cands.map((c) => path.join(dir, c + ".mjs")).find((p) => fs.existsSync(p));
  if (!file) { missing.push(n); continue; }
  let mod = await import(file);
  for (let i = 0; i < 3 && !mod.__iconData; i++) {
    const m = fs.readFileSync(file, 'utf8').match(/from '\.\/([^']+)'/);
    if (!m) break;
    file = path.join(dir, m[1]);
    mod = await import(file);
  }
  if (!mod.__iconData) { missing.push(n); continue; }
  out[n] = mod.__iconData.node.map(([tag, a]) => shape(tag, a)).filter(Boolean).map(absStart);
}
const js = ".pragma library\n// Ícones Lucide (ISC) convertidos em caminhos SVG de 24x24, traço 2, pontas redondas. Gerado por tools/icons.mjs.\nvar paths = " + JSON.stringify(out, null, 1) + ";\n";
fs.writeFileSync(new URL("../src/qml/Icons.js", import.meta.url).pathname, js);
console.log("ok", Object.keys(out).length, "faltando:", missing.join(" "));
