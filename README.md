# ButureArt (nativo)

Port do ButureArt para **Qt 6 Quick/QML + C++**. Mesmo visual (estilo Xcode), mesmos atalhos e **o mesmo formato de projeto** (`~/ButureArt/*.butureart`, ver `src/FORMATO.md`). O motivo do port: a pressão da caneta (Wacom One CTL-672) chega pelo protocolo de tablet do Wayland direto num `QTabletEvent`, sem a camada WebKitGTK.

## Usar
    bin/build && bin/test
    cmake --install build --prefix ~/.local
    butureart [pasta.butureart]

## Atalhos
B/E/G/I/H/P ferramentas · 1–4 pincéis · `[` `]` tamanho · Ctrl+Z / Ctrl+Shift+Z · Ctrl+S · `,` `.` quadro anterior/próximo · Enter novo quadro · Ctrl+D duplicar · Ctrl+R reproduzir · Alt+O papel vegetal · Ctrl+0 / Ctrl+Alt+0 / Ctrl+Shift+Y painéis · Ctrl+Shift+O abrir rápido · Home ajustar vista. Botão lateral 1 da caneta = mover a tela, botão 2 = borracha.

## Portado
Pincéis (lápis/nanquim/pincel/borracha) com pressão, 4 modos de suavização, camadas (blend, recorte, bloqueio), quadros e duração, papel vegetal e mesa de luz, reprodução, balde, conta-gotas, pivô, desfazer, autosave + backups, abas.

## Ainda não portado
Mapas e tilesets, ferramentas de rig (warp, laço, ossos), referências, biblioteca, janela de preview, remapeamento de botões / curva de pressão, rotação da tela com R+arrastar, arrastar quadros para reordenar (há menu de contexto).

## Testes
`bin/test` (QtTest offscreen, inclui a janela real e o projeto antigo). `tools/test-real.sh` pilota o app real no Wayland com uma caneta virtual (uinput) e analisa o log de pressão. `BUTUREART_SHOTS=<pasta> ./build/butureart_tests screenshots` gera capturas dos painéis.
