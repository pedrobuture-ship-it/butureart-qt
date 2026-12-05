<p align="center"><img src="docs/logo.png" width="140" alt="ButureArt: um tatu-bola"></p>

<h1 align="center">ButureArt</h1>

<p align="center">Estúdio 2D para personagens, animação quadro a quadro e mapas, feito para mesa digitalizadora no Linux.<br>
Qt 6 Quick/QML + C++, pressão da caneta direto do Wayland.</p>

<p align="center"><img src="docs/img/editor.png" alt="Editor: camadas, linha do tempo e papel vegetal com o tatu rolando"></p>

Port do ButureArt para **Qt 6 Quick/QML + C++**. Mesmo visual (estilo Xcode), mesmos atalhos e **o mesmo formato de projeto** (`~/ButureArt/*.butureart`, ver `src/FORMATO.md`). O motivo do port: a pressão da caneta (Wacom One CTL-672) chega pelo protocolo de tablet do Wayland direto num `QTabletEvent`, sem a camada WebKitGTK. A cor padrão é um amarelo fosco; o tatu-bola é o mascote.

## Em destaque

**Camadas que você escolhe onde aparecem.** Cada camada tem olhos separados para a tela, o papel vegetal, a prévia e a exportação, mais solo, grupos, vistas salvas e esconder a camada só em alguns quadros. Cada quadro também tem um olho na linha do tempo para sair do papel vegetal dos outros.

**Tamanho livre.** O quadro pode ter qualquer largura e altura de 16 a 8192 px (1920×1080, 1080×1920…), e dá para mudar depois em Projeto › Tamanho da tela, mantendo o desenho no tamanho ou escalando.

**Pincel e exportação.** O pincel tem pressão com curva ajustável, quatro modos de suavização e botões laterais remapeáveis. Exporta spritesheet com JSON no estilo Aseprite, `SpriteFrames.tres` do Godot, sequência PNG, GIF, APNG, WebP, MP4 e WebM, inclusive pela linha de comando.

<p align="center">
  <img src="docs/img/pincel.png" width="49%" alt="Painel do pincel">
  <img src="docs/img/exportar.png" width="49%" alt="Janela de exportação">
</p>

## Usar
    bin/build && bin/test
    cmake --install build --prefix ~/.local
    butureart [pasta.butureart]

## Atalhos
B/E/G/I/H/P ferramentas · S seleção (Enter aplica, Esc cancela, Delete apaga) · X caixas do quadro · 1–4 pincéis · `[` `]` tamanho · Ctrl+Z / Ctrl+Shift+Z · Ctrl+S · `,` `.` quadro anterior/próximo · Enter novo quadro · Ctrl+D duplicar · Ctrl+R reproduzir · Alt+O papel vegetal · Ctrl+0 / Ctrl+Alt+0 / Ctrl+Shift+Y painéis · Ctrl+Shift+O abrir rápido · Home ajustar vista. Botão lateral 1 da caneta = mover a tela, botão 2 = borracha.

## Portado
Pincéis (lápis/nanquim/pincel/borracha) com pressão, 4 modos de suavização, camadas (blend, recorte, bloqueio), quadros e duração, papel vegetal e mesa de luz, reprodução, balde, conta-gotas, pivô, desfazer, autosave + backups, abas.

Também: camadas por contexto (tela/papel vegetal/prévia/exportação), grupos, vistas, solo, referências, preview flutuante, ajustes da caneta, seleção e transformação, caixas por quadro, balde em todos os quadros, exportação (sheet, Godot, GIF, vídeo…) e linha de comando `butureart export|check`.

## Ainda não portado
Mapas e tilesets, ferramentas de rig (warp, laço, ossos), biblioteca. Veja `ROADMAP.md` para o que mais falta.

## Site
A página do projeto vive em outro repositório: **[butureartsite](https://github.com/pedrobuture-ship-it/butureartsite)** (HTML estático em português e inglês, no estilo do site do ButureBlocks, com o amarelo fosco do app). Ainda não está publicada em nenhum endereço.

As capturas do site saem deste app. Depois de mudar o visual, refaça-as e copie para `assets/shots/` do repositório do site:

    BUTUREART_SHOTS=/tmp/shots QT_QPA_PLATFORM=offscreen ./build/butureart_tests siteShots   # 1600×1000, com o tatu de docs/art/tatu.png
    magick /tmp/shots/editor.png -quality 88 editor.webp                                       # e as demais

`docs/img/` tem as fotos usadas neste README (`readmeShots` as refaz) e `docs/art/` o desenho do tatu-bola usado nas capturas.

## Testes
`bin/test` (QtTest offscreen, inclui a janela real e o projeto antigo). `tools/test-real.sh` pilota o app real no Wayland com uma caneta virtual (uinput) e analisa o log de pressão. `BUTUREART_SHOTS=<pasta> ./build/butureart_tests screenshots` gera capturas dos painéis.

## Licença
**Código aberto para estudo e uso não comercial.** O ButureArt está sob a [PolyForm Noncommercial 1.0.0](LICENSE): você pode estudar, usar (em casa, na escola, na faculdade), modificar e compartilhar, mas **não pode vender nem usar comercialmente**, e qualquer cópia ou versão modificada precisa manter o aviso de autoria do arquivo [`NOTICE`](NOTICE) (crédito a Pedro Buture). Não é "open source" no sentido da OSI, justamente por proibir o uso comercial. Componentes de terceiros: [`THIRD-PARTY.md`](THIRD-PARTY.md).

## Apoie o projeto
O ButureArt é gratuito. Se ele ajudou você, dá para apoiar o desenvolvimento com um Pix de qualquer valor. Chave Pix (aleatória): `853777c5-b781-47fc-97b7-9238093c640f`.
