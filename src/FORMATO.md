# Formato de projeto do ButureArt

Um projeto é uma **pasta `nome.butureart/`** com JSON simples e PNG com fundo transparente. Nada é binário
proprietário: este arquivo descreve tudo o que é necessário para converter o projeto para qualquer engine
(Godot, Unity, Phaser, Tiled…). Todos os JSON são UTF-8; ângulos em **radianos**; coordenadas em **pixels**,
com a origem no canto superior esquerdo e o eixo Y apontando para baixo.

```
meujogo.butureart/
  project.json                      lista de personagens/mapas/tilesets e o tamanho padrão do canvas
  FORMATO.md                        este arquivo
  personagens/
    heroi/
      personagem.json               camadas, pivô, esqueleto (rig) e poses
      idle/                         uma pasta por animação
        animacao.json               fps, repetição, duração de cada quadro, pivôs
        0001.png 0002.png …         quadro FINAL já composto (é este que a engine usa)
        camadas/0001/linha.png …    camadas separadas do quadro (só as que têm desenho)
        tracos/0001.json            traços vetoriais do quadro (pontos + pressão)
  mapas/
    fase-1/
      mapa.json                     grade, camadas, objetos
      preview.png                   imagem do mapa inteiro (miniatura)
      fundo-<camada>.png            imagens de fundo (parallax)
  tilesets/
    grama/
      tileset.json                  tamanho do tile, colunas/linhas, grupos de autotile, tiles sólidos
      tileset.png                   a imagem do tileset
  referencias/                      imagens de referência (NÃO fazem parte do jogo)
  .butureart/backups/                  cópias automáticas dos .json (pode ignorar)
```

Os nomes das pastas (`heroi`, `idle`, `fase-1`) são *ids* estáveis; o campo `name` dos JSON é o nome exibido e pode ser diferente.

---

## project.json

```json
{
  "app": "butureart", "version": 1,
  "name": "Meu jogo", "createdAt": "2026-12-01T00:00:00.000Z",
  "fps": 12,
  "canvas": { "w": 1024, "h": 1024 },
  "characters": ["heroi"], "maps": ["fase-1"], "tilesets": ["grama"],
  "references": [ { "id": "pose", "name": "pose", "file": "pose.png", "x": 0, "y": 0, "scale": 1, "opacity": 0.5, "visible": true, "above": false } ]
}
```

`canvas` é só o padrão para novos personagens; o tamanho real de cada personagem está em `personagem.json`.

## personagens/<id>/personagem.json

```json
{
  "version": 1, "name": "Herói",
  "canvas": { "w": 1024, "h": 1024 },
  "pivot": { "x": 512, "y": 922 },
  "layers": [ { "id": "linha", "name": "Linha", "visible": true, "locked": false, "opacity": 1,
                "blend": "normal", "clip": false, "inFinal": true, "fillRef": true } ],
  "animations": ["idle", "walk"],
  "rig": { "bones": [ … ], "poses": [ … ] }
}
```

- **`layers`** está em ordem **de baixo para cima** (a última é a que fica por cima).
- `opacity` 0..1. `blend`: `normal` | `multiply` | `screen` | `overlay` (como no canvas HTML).
- `clip: true` = a camada só aparece onde a camada normal logo abaixo tem desenho (ex.: sombra recortada pela cor).
- `inFinal: false` = não entra no PNG final composto (o "rascunho").
- `pivot` é o ponto de apoio padrão (normalmente os pés). Cada quadro pode ter um pivô próprio (veja abaixo).

### rig (opcional)
`bones[]`: `{ id, name, parent|null, x, y, angle, length, layers[] }` — a articulação (cabeça) em repouso está em
`(x, y)`, aponta na direção `angle` e tem `length` px; `layers` são as camadas-peça que o osso carrega.
`poses[]`: `{ id, name, rot: { <boneId>: radianos }, root: { x, y } }` — rotação de cada osso em relação ao repouso
e deslocamento do corpo. Os quadros gerados a partir de poses já vêm como PNG; o rig só é necessário se você quiser
animar por esqueleto na engine.

## animacao.json

```json
{
  "version": 1, "name": "Walk", "fps": 12, "loop": "loop", "tags": ["andar"],
  "frames": [
    { "file": "0001", "hold": 1, "pivot": null },
    { "file": "0002", "hold": 2, "pivot": { "x": 500, "y": 920 } }
  ]
}
```

- **`file`** é o número do PNG (`0001.png`) — sempre sequencial, na ordem de reprodução.
- **`hold`**: quantos "ticks" de `1/fps` segundo o quadro fica na tela (≥ 1). A duração do quadro é `hold / fps` s.
- **`pivot`**: ponto de apoio deste quadro; `null` = usa o `pivot` do personagem. Para encaixar um quadro na engine,
  posicione a imagem de modo que esse ponto caia na posição do personagem.
- **`loop`**: `loop` (repete), `pingpong` (vai e volta, sem repetir as pontas) ou `once` (uma vez).
- Todos os PNG de uma animação têm o **mesmo tamanho** (o `canvas` do personagem).

Spritesheet: junte `0001.png … NNNN.png` em grade (a ordem é a do número). Para GIF/vídeo repita cada quadro `hold` vezes.

### camadas/ e tracos/ (para edição, não para a engine)
- `camadas/0001/<idDaCamada>.png`: o conteúdo bruto de cada camada daquele quadro. Camadas vazias não existem como arquivo.
- `tracos/0001.json`: `{ "version": 1, "strokes": [ { "layer", "brush", "size", "color", "erase", "points": [[x, y, pressão], …] } ] }`.
  Pressão 0..1. Serve para gerar intermediários e para quem quiser redesenhar os traços como vetor.

---

## mapas/<id>/mapa.json

```json
{
  "version": 1, "name": "Fase 1",
  "cols": 40, "rows": 22, "tileSize": 32, "tileset": "grama",
  "layers": [
    { "id": "fundo", "name": "Fundo", "kind": "background", "visible": true, "locked": false, "opacity": 1,
      "image": "fundo-fundo.png", "parallax": 0.5 },
    { "id": "chao", "name": "Chão", "kind": "tiles", "visible": true, "locked": false, "opacity": 1,
      "data": [[-1,-1,12,…], …], "auto": [[0,0,1,…], …] },
    { "id": "colisao", "name": "Colisão", "kind": "collision", …, "data": [[0,0,1,…], …] }
  ],
  "objects": [ { "id": "inicio", "type": "spawn", "name": "Início", "x": 480, "y": 256, "w": 32, "h": 32,
                 "character": null, "animation": null, "props": { "fase": "1" } } ]
}
```

- A grade tem `cols × rows` células de `tileSize` px. As camadas estão **de baixo para cima**.
- **`kind: "tiles"`**: `data` é uma lista de `rows` linhas com `cols` números. `-1` = célula vazia; `n ≥ 0` = índice do tile
  no tileset. O tile `n` está na coluna `n % columns` e na linha `floor(n / columns)` do `tileset.png` (cada tile tem
  `tileset.tileSize` px; se for diferente do `tileSize` do mapa, redimensione). `auto` guarda de qual grupo de autotile a
  célula veio (`0` = tile comum; `k` = grupo de índice `k-1`) — o `data` já está resolvido, `auto` só é útil para re-editar.
- **`kind: "collision"`**: `data` com `1` = sólido, `0` = livre.
- **`kind: "background"`**: `image` é um PNG ao lado do `mapa.json`, esticado para cobrir o mapa; `parallax` de 0 (parado)
  a 1 (acompanha a câmera como o resto do mapa).
- **`objects`**: `x, y` em px do mapa (canto superior esquerdo; para `character`, o ponto do **pivô/pés**), `w, h` em px.
  `type`: `spawn` | `door` | `enemy` | `trigger` | `item` | `character` | `custom`. `props` são pares chave/valor livres.
  Em `character`, `character`/`animation` apontam para `personagens/<id>/<animação>`; `h` é a altura em que o canvas inteiro
  do personagem aparece no mapa (escala = `h / canvas.h`).

## tilesets/<id>/tileset.json

```json
{ "version": 1, "name": "Grama", "tileSize": 32, "columns": 16, "rows": 8,
  "autotiles": [ { "id": "terra", "name": "Terra", "mode": "blob47", "firstTile": 0 } ],
  "solid": [3, 4, 5] }
```

- `solid`: índices dos tiles sólidos.
- **Autotile.** Cada grupo ocupa tiles **consecutivos** a partir de `firstTile` (47 para `blob47`, 16 para `simple16`).
  Os bits dos vizinhos são: N=1, NE=2, E=4, SE=8, S=16, SW=32, W=64, NW=128. Fora do mapa conta como vizinho "igual".
  - `simple16`: índice = (N?1:0) | (E?2:0) | (S?4:0) | (W?8:0).
  - `blob47`: reduza a máscara — um canto só vale se as duas arestas ao lado dele também valem (NE exige N e E; SE exige E e S;
    SW exige S e W; NW exige W e N). O índice do tile é a **posição da máscara reduzida nesta lista ordenada**:
    `[0, 1, 4, 5, 7, 16, 17, 20, 21, 23, 28, 29, 31, 64, 65, 68, 69, 71, 80, 81, 84, 85, 87, 92, 93, 95, 112, 113, 116, 117, 119, 124, 125, 127, 193, 197, 199, 209, 213, 215, 221, 223, 241, 245, 247, 253, 255]`.
  Como o `data` do mapa já guarda o tile resolvido, você só precisa disto se quiser recalcular as bordas na engine.

---

## Receitas rápidas
- **Godot 4**: cada animação vira um `SpriteFrames` (um quadro por PNG, repetindo `hold` vezes ou usando `duration = hold`),
  `speed = fps`. O mapa vira `TileMapLayer` com o `tileset.png` (atlas `tileSize × tileSize`, `columns × rows`).
- **Tiled**: `tileset.png` + `columns`/`tileSize` formam o tileset; `data` (linhas) → camada de tiles com GID = índice + 1 (0 = vazio).
- **Spritesheet**: concatene `NNNN.png` por ordem; o JSON de `animacao.json` dá os tempos.
