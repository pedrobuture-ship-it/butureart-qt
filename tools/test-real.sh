#!/usr/bin/env bash
# Autoteste do app real: caneta virtual (uinput) -> Wayland tablet protocol -> Qt -> canvas.
# Uso: systemd-inhibit --what=idle:sleep tools/test-real.sh   (mexe no cursor por alguns segundos)
set -u
cd "$(dirname "$0")/.."
S=${BUTUREART_TEST_DIR:-${TMPDIR:-/tmp}/butureart-real}
rm -rf "$S"; mkdir -p "$S"
[ "${SKIP_BUILD:-0}" = 1 ] || bin/build >/dev/null || exit 1
# um projeto de teste (cópia), para o autosave não mexer nos projetos do usuário
mkdir -p "$S/proj" && cp -r "${BUTUREART_TEST_PROJECT:-$HOME/ButureArt/meu-jogo.butureart}" "$S/proj/teste.butureart"
BUTUREART_PENLOG="$S/pen.log" ./build/butureart "$S/proj/teste.butureart" >"$S/app.log" 2>&1 &
APP=$!
trap 'kill $APP 2>/dev/null' EXIT
ADDR=""
for i in $(seq 1 40); do
  ADDR=$(hyprctl clients -j | python3 -c "
import json,sys
for c in json.load(sys.stdin):
    if c['pid']==$APP: print(c['address'])")
  [ -n "$ADDR" ] && break; sleep 0.25
done
[ -n "$ADDR" ] || { echo "a janela não apareceu"; tail "$S/app.log"; exit 1; }
hyprctl dispatch setfloating "address:$ADDR" >/dev/null
hyprctl dispatch resizewindowpixel "exact 1500 900,address:$ADDR" >/dev/null
hyprctl dispatch movewindowpixel "exact 200 90,address:$ADDR" >/dev/null
sleep 2
read -r WX WY WW WH WS < <(hyprctl clients -j | python3 -c "
import json,sys
for c in json.load(sys.stdin):
    if c['pid']==$APP: print(c['at'][0],c['at'][1],c['size'][0],c['size'][1],c['workspace']['id'])")
DPMS=$(hyprctl monitors -j | python3 -c "import json,sys;print(int(all(m['dpmsStatus'] for m in json.load(sys.stdin))))")
CURWS=$(hyprctl activeworkspace -j | python3 -c "import json,sys;print(json.load(sys.stdin)['id'])")
if [ "$DPMS" != 1 ] || [ "$WS" != "$CURWS" ]; then
  echo "ABORTADO: app fora da tela (tela ligada=$DPMS, workspace app=$WS atual=$CURWS); não vou injetar a caneta."; exit 2
fi
# a área do canvas: depois do navegador (250), abaixo das abas/caminho (100), antes do inspector (280) e acima da linha do tempo (190)
CX=$((WX+255+(WW-255-285)/2)); CY=$((WY+100+(WH-100-22-195)/2)); HALF=$(((WW-540)/4)); VH=$(((WH-320)/4))
echo "janela=$WX,$WY ${WW}x$WH"
# 1) traço lento com pressão subindo de 0,05 a 1,0
python3 tools/virtual_pen.py 1920 1080 stroke $((CX-HALF)) $CY $((CX+HALF)) $CY 160 0.05 1.0
sleep 0.5
# 2) botão lateral 2 (BTN_STYLUS2) apertado antes de encostar a ponta
python3 tools/virtual_pen.py 1920 1080 stroke $CX $((CY-VH)) $CX $((CY+VH)) 80 0.6 0.6 2
sleep 0.5
# 3) botão lateral 1 (BTN_STYLUS)
python3 tools/virtual_pen.py 1920 1080 stroke $((CX-HALF/2)) $((CY+VH/2)) $((CX+HALF/2)) $((CY+VH/2)) 80 0.6 0.6 1
sleep 0.8
sleep 1.5
grim -g "$WX,$WY ${WW}x$WH" "$S/real.png" 2>/dev/null
echo "salvo em disco:"; ls -la --time-style=+%T "$S/proj/teste.butureart/personagens/heroi/idle/camadas/0001/" 2>/dev/null | tail -n +2
python3 - "$S/pen.log" <<'PY'
import sys, collections
rows=[l.split() for l in open(sys.argv[1]) if l.strip()]
print("amostras:", len(rows))
strokes=[]; cur=None
for t,kind,x,y,p,b in rows:
    t=int(t); p=float(p); b=int(b)
    if kind=="down": cur={"t0":t,"p":[p],"b":set([b]),"n":1}
    elif cur and kind=="move" and b&1: cur["p"].append(p); cur["b"].add(b); cur["n"]+=1
    elif cur and kind=="up": cur["t1"]=t; strokes.append(cur); cur=None
for i,s in enumerate(strokes,1):
    lv=len(set(round(v*8192) for v in s["p"]))
    dur=(s.get("t1",s["t0"])-s["t0"])/1e6
    print(f"traço {i}: {s['n']} amostras, níveis de pressão={lv}, p {min(s['p']):.3f}..{max(s['p']):.3f}, botões vistos={sorted(s['b'])}, {s['n']/max(dur,1e-3):.0f} amostras/s")
PY
echo "captura: $S/real.png"
