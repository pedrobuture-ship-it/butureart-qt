# ButureArt nativo: plano do port para Qt Quick + C++

Este é o plano para refazer o ButureArt (hoje Tauri 2 + Rust + React/TS, ~10,8 mil linhas) em **C++ e Qt 6 Quick/QML**,
nesta pasta (`projetoartefinal/`). O app atual continua funcionando até o novo chegar no mesmo ponto.

---

## 1. Vale a pena? Sim, e o motivo principal é a caneta

### Por que a pressão está ruim hoje
O problema vem da arquitetura, não de algum ajuste que faltou:

1. O **WebKitGTK entrega a caneta como mouse, com pressão fixa 0,5**. O navegador não sabe que existe uma caneta.
2. Por isso o `pen.rs` intercepta os `GdkEvent` no widget e manda cada amostra para o JS por um `Channel` do Tauri (IPC serializado).
3. O `nativePen.ts` tenta **adivinhar** qual amostra do GTK corresponde a cada `PointerEvent` do WebKit,
   pela proximidade (até 14 px e 150 ms), e ainda **aprende a escala** (dpr 1,18) por tentativa.

Cada traço passa por dois fluxos de eventos que chegam em ritmos diferentes e são casados por heurística. Daí vêm
pressão "pulando", começos e finais de traço errados, botões laterais que somem (o GTK não os repete no movimento) e
latência extra. Dá para ajustar a heurística, mas nunca fica certo de verdade.

### O que muda com Qt
- O `qt6-wayland` implementa o protocolo de mesa do Wayland (`tablet-unstable-v2`), que o Hyprland suporta.
  Cada amostra da mesa chega como **um `QTabletEvent` só**, com posição em ponto flutuante, **pressão real**, botões
  (ponta = `LeftButton`, laterais = `MiddleButton`/`RightButton`), tipo de ponta (caneta/borracha) e o
  `QPointingDevice` de origem. Sem casamento, sem IPC e sem aprender escala, porque o Qt já trata a escala fracionária.
- O canvas e a UI ficam no mesmo processo e na mesma linguagem. O traço vai do evento ao pixel sem passar por JSON.
- A UI em QML é desenhada na GPU pelo scene graph, então animações, painéis e timeline não disputam com o canvas.
- O sistema já tem o necessário instalado: `qt6-base`, `qt6-declarative`, `qt6-wayland`, `qt6-shadertools` 6.12, `cmake` e `g++`.

### O custo
É uma **reescrita**: as ~10,8 mil linhas de TS/React e o Rust viram C++ e QML. O formato de arquivo (`FORMATO.md`) **não
muda**, então os projetos em `~/ButureArt/*.butureart` continuam abrindo e a migração é transparente. A lógica pura
(pincel, suavização, MLS, IK, autotile, balde) é matemática e vira C++ quase linha a linha. Os testes do vitest servem
de especificação.

### Alternativa barata (descartada como destino final)
Trocar o WebKitGTK pelo Chromium (Electron) com `--ozone-platform=wayland` *pode* entregar `PointerEvent` com pressão
real e manteria o código TS. É preciso testar se o Chromium atual no Hyprland faz isso. Mesmo funcionando, o canvas
continuaria sendo um canvas web, com mais latência e menos controle sobre a mesa. Se a **Fase 0** abaixo falhar, este é
o plano B.

**Decisão:** começar pela Fase 0, que serve de prova de vai/não vai. Ela leva pouco tempo e mostra com a mesa de
verdade se a caneta no Qt resolve o problema, antes de portar o resto.

---

## 2. Arquitetura nova

```
projetoartefinal/
  CMakeLists.txt         biblioteca butureart_core (tudo menos main.cpp) + app + testes
  bin/build  bin/test    cmake em build/; ctest offscreen
  src/
    main.cpp             cria app, Theme, Translator, Workspace; registra os tipos QML
    input/               TabletInput: filtro de eventos da janela -> PenSample (sem heurística)
    engine/              C++ puro, sem QML: pincel, suavização, balde, cor, viewport, histórico, tiles, composição
    project/             modelo do projeto, JSON (FORMATO.md), salvamento automático atômico, backups, nomes
    anim/                documento de animação, quadros, papel vegetal, playback
    rig/                 MLS, esqueleto/IK, intermediários, poses, laço
    maps/                tileset, autotile 47/16, mapa, camadas, objetos
    items/               QQuickItems que desenham: PaintCanvas, MapCanvas, TilesetCanvas, Thumbnail
    qml/                 Main.qml e componentes (Navigator, Editor, JumpBar, Inspector, Timeline, Toolbar…)
    i18n/                en.json (fonte) + pt.json
  tests/                 QtTest: motor, formato, rig, mapas, janela real com caneta sintética
  tools/                 virtual_pen.py (copiado) + test-real.sh para o app real
```

A estrutura já foi gerada (o starter `omarchy-make-app`: CMake, tema do Omarchy, tradutor e testes passando). Como o
app é grande, o `src/` ganha subpastas e o `file(GLOB …)` do CMake passa a ser `GLOB_RECURSE`.

### Divisão C++ / QML
- **C++**: todo o estado e toda a lógica. `Workspace`/`ProjectModel`/`AnimDocument`/`MapDocument` são `QObject`s com
  `Q_PROPERTY … NOTIFY` e `Q_INVOKABLE`. Árvores e listas são `QAbstractItemModel`s (navigator, camadas, quadros, tiles).
- **QML**: só layout e interação (layout estilo Xcode, atalhos como `Shortcut`, popovers e diálogos).
- **Canvas**: um `QQuickItem` C++ próprio (`PaintCanvas`), descrito abaixo.

### Entrada da caneta (`src/input/`)
- O `QQuickItem` **não tem** `tabletEvent()` (conferido no `qquickitem.h` 6.12). Por isso o `PaintCanvas` instala um
  **filtro de eventos na `QQuickWindow`**, que vê `TabletPress/Move/Release` antes da entrega aos itens. Ele converte a
  posição com `mapFromScene()`, toma o evento quando começa dentro do canvas (o Qt então não sintetiza mouse) e deixa
  passar quando é fora (assim a caneta clica botões normalmente).
- Máquina de estados igual à do `ViewBase` atual, guiada pelo estado da ponta e não pelo tipo do evento:
  ponta desce → começa o traço (borracha se o lateral 2 estiver apertado, mover tela se for o lateral 1);
  ponta sobe → termina o traço. `TabletMove` sem botões = pairar (contorno do pincel).
- `AA_CompressTabletEvents` fica desligado (é o padrão), para receber todas as amostras da mesa.
- Mouse usa pressão fixa de 0,6. A roda dá zoom; botão do meio move a tela.
- Diagnóstico embutido (o "quadro de teste ao vivo" dos Ajustes da mesa): pressão atual, Hz, níveis distintos no
  último traço, botões e nome do dispositivo.
- `BUTUREART_PENLOG=<arquivo>` grava cada amostra recebida, para os testes no app real.

### Desenho na tela
- Pixels na **CPU em tiles de 256×256** (`QImage` ARGB32 premultiplicado por tile e por camada), como o Krita.
  O pincel carimba dabs nos tiles. Só os tiles sujos sobem como textura.
- `PaintCanvas::updatePaintNode` monta um `QSGNode` por tile visível (`QSGSimpleTextureNode`) com a transformação da
  vista (mover/zoom/girar), sem redesenhar a cena inteira a cada amostra. Composição das camadas: um cache das de baixo
  e um das de cima (como o `composeFrame` atual), com recomposição só no retângulo sujo.
- O `QQuickRhiItem` (shaders próprios) fica para depois, se for preciso (ex.: pincéis com textura, cenas enormes).
  Não é necessário para pressão nem latência.
- Contorno do pincel: um item QML leve que segue `canvas.hoverPos` (só `transform`), sem repintar o canvas.

---

## 3. Mapa do port (atual → novo)

| Atual | Linhas | Novo |
|---|---:|---|
| `src-tauri/src/pen.rs`, `src/input/nativePen.ts` | ~230 | **some**. `input/TabletInput` (~120 linhas, sem heurística) |
| `src/input/pressure.ts` | 65 | `engine/pressure.{h,cpp}` (curva, resumo de pressão) |
| `engine/brush.ts`, `paint.ts`, `smoothing.ts` | ~900 | `engine/brush`, `engine/stroke`, `engine/smoothing` (modos do Krita mantidos) |
| `engine/flood.ts`, `color.ts`, `history.ts`, `viewport.ts`, `paperFrame.ts` | ~500 | `engine/` correspondentes; histórico com comandos (desfazer por tile alterado) |
| `engine/viewBase.ts`, `animView.ts`, `toolRegistry.ts` | ~1000 | `items/PaintCanvas` + `engine/tools` |
| `engine/animDoc.ts`, `playback.ts` | ~300 | `anim/AnimDocument`, `anim/Playback` (`QTimer` sincronizado à janela) |
| `project/*` (types, serialize, persistence, store, actions, naming, refs, docs) | ~1500 | `project/` com `QJsonDocument`, `QSaveFile` e salvamento automático em thread |
| `platform/fs.ts` + `src-tauri/src/fsx.rs` + `lib.rs` | ~400 | **some o IPC**: `project/Storage` em C++ (confinamento à pasta, escrita atômica, backups) |
| `rig/*` (mls, skeleton, inbetween, ops, render, tools, state, panel) | ~1350 | `rig/` em C++ e `qml/RigPanel.qml` |
| `maps/*` (model, autotile, actions, MapView, TilesetView, render…) | ~2200 | `maps/` em C++, `items/MapCanvas`, `items/TilesetCanvas` |
| `maps/*.tsx` (paleta, biblioteca, painéis, editor de tileset) | ~700 | `qml/maps/*.qml` |
| `ui/*.tsx` (Workspace, Navigator, EditorArea, Inspector, Timeline, Toolbar, Dialogs, ColorPicker, Welcome, kit) | ~1800 | `qml/*.qml`. Navigator = `TreeView`, abas = `TabBar` + `StackLayout`, timeline = `ListView` horizontal |
| `styles/app.css` | 315 | `Theme` (paleta do Omarchy, claro/escuro) + componentes QML próprios no estilo Xcode |
| `selftest.ts` | 130 | `BUTUREART_SELFTEST` em C++ |

---

## 4. Fases

Cada fase termina com `bin/test` verde, a janela conferida (`omarchy agent look app`) e um commit.

### Fase 0: prova da caneta (vai/não vai)
- `TabletInput` + um `PaintCanvas` mínimo (uma camada, pincel redondo com tamanho pela pressão, borracha, desfazer,
  mover/zoom) e o painel de diagnóstico.
- Teste offscreen: mandar `QTabletEvent`s sintéticos para a janela e conferir que o traço engrossa com a pressão e que a
  borracha e o mover tela respondem aos botões laterais.
- Teste no app real: `tools/virtual_pen.py` (uinput) desenha um traço com pressão de 0,05 a 1,0. Com
  `BUTUREART_PENLOG`, conferir as amostras e capturar a janela com `grim`.
- **Teste com a Wacom de verdade (você)**: traço lento, rápido, cílios, os botões laterais.
- **Critério para seguir:** pressão contínua (centenas de níveis distintos num traço lento), taxa de amostras igual à
  da mesa, botões laterais corretos sem depender de pointerdown, e traço acompanhando a caneta sem atraso visível.
  Se não passar, parar aqui e avaliar o plano B.

### Fase 1: motor de desenho completo
Tiles, camadas (rascunho, cor, sombra recortada, linha), composição com cache, lápis/nanquim/pincel/borracha com as
curvas atuais, os 4 modos de suavização portados de `smoothing.ts`, balde que fecha falhas, conta-gotas, girar a tela,
contorno do pincel que segue a pressão e desfazer ilimitado. Portar os testes do vitest do motor para QtTest, com os
mesmos valores esperados.

### Fase 2: projeto e formato
Modelo do projeto, leitura e gravação **idênticas ao `FORMATO.md`**, salvamento automático atômico, backups em
`.butureart/`, `Ctrl+S`. Teste de compatibilidade: abrir um projeto salvo pelo app atual, salvar de novo e comparar o
JSON (igual) e os PNGs (pixel a pixel).

### Fase 3: interface estilo Xcode
Toolbar (▶/■, scheme, activity view, biblioteca), Navigator com abas e filtro, editor com abas e jump bar, Inspector
(ferramenta, camadas, propriedades), área inferior recolhível, painéis redimensionáveis com o layout salvo por
projeto, abrir rápido (`Ctrl+Shift+O`), biblioteca (`Ctrl+Shift+L`), tela de boas-vindas, todos os atalhos do
`README.md` atual e tema claro/escuro seguindo o Omarchy.

### Fase 4: animação
Timeline com duração por quadro, papel vegetal (anterior vermelho, próximo verde), mesa de luz, preview em loop, pivô,
tags, duplicar espelhado e miniaturas animadas no Navigator.

### Fase 5: continuar a pose (rig)
MLS rígido/elástico com pinos, laço para separar peças, esqueleto com FK e IK de 2 ossos, poses guardadas, quadros entre
poses com suavização e intermediários de traço. Portar os testes de `mls`/`skeleton`/`inbetween`.

### Fase 6: mapas
Tilesets desenhados ou importados, editor de tileset, camadas de tiles, colisão e fundo com parallax, autotile 47/16
com modelo-guia, carimbo, retângulo, balde, seleção (copiar/colar/espelhar), objetos e personagens no mapa.

### Fase 7: acabamento e troca
Ajustes da mesa (curva de pressão com editor, mapeamento dos botões, quadro de teste), `bench` de desempenho num canvas
de 2048 px, `cmake --install … --prefix ~/.local` para aparecer no launcher, README novo. Quando tudo do app atual
estiver coberto, o app Tauri é aposentado.

---

## 5. Testes

| Nível | Como |
|---|---|
| Lógica (motor, rig, mapas, formato) | QtTest em `tests/`, portando os 70 testes do vitest com os mesmos números |
| Janela | carregar o `Main.qml` real offscreen, dirigir com `QTest` (teclas, cliques) e `QTabletEvent`s sintéticos. Falha com qualquer aviso do QML |
| App real | `tools/test-real.sh`: build, abrir com `BUTUREART_SELFTEST`/`BUTUREART_PENLOG`, injetar traços com `virtual_pen.py`, medir a janela com `hyprctl clients -j`, capturar com `grim`. Rodar com `systemd-inhibit` (a tela apagada travou testes antes) |
| Visual | `omarchy agent look app` em tema escuro, claro (`--theme catppuccin-latte`) e com os diálogos abertos (`--keys`) |
| Compatibilidade | projetos salvos pelo app atual abrem e voltam a salvar iguais |

---

## 6. Riscos e respostas

| Risco | Resposta |
|---|---|
| O Qt mapear os botões laterais de outro jeito no Wayland | A Fase 0 confere com a caneta virtual e com a mesa; o mapeamento fica configurável nos Ajustes da mesa |
| A caneta encostar com o lateral já apertado (problema que o WebKit tinha) | A máquina de estados segue o bit da ponta em todo evento, não o tipo do evento |
| Canvas grande ficar lento | Tiles + só subir o que sujou + cache das camadas; `bench` desde a Fase 1 |
| O visual Material não parecer o Xcode | Componentes QML próprios (`kit/`) em vez dos controles padrão onde fizer diferença |
| Port longo deixar o app parado | O app atual continua sendo o de uso até a Fase 7; o formato é o mesmo, dá para alternar |
| Fase 0 não passar | Plano B: Electron/Chromium no Wayland, mantendo o código TS |
