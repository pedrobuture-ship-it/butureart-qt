# Site do ButureArt

Página estática (HTML, CSS e um pouco de JS, sem build), no mesmo estilo do site do ButureBlocks, com o amarelo fosco do app. Português e inglês.

```
index.html  styles.css  app.js  i18n-en.js  _headers
assets/     logo.svg, foto, QR do Pix, fonte Inter, capturas (webp) e og.jpg
```

## Ver localmente
```bash
python3 -m http.server -d site 8080   # http://localhost:8080
```

## Capturas
Saem do próprio app: `BUTUREART_SHOTS=<pasta> ./build/butureart_tests siteShots` (1600×1000, com o tatu de `docs/art/tatu.png`). Converta para webp com `magick x.png -quality 88 x.webp`.

## Licença
Textos e imagens: CC BY-NC 4.0 (veja `LICENSE`). O código segue a PolyForm Noncommercial 1.0.0 do repositório. A fonte Inter é SIL OFL 1.1.
