# ButureArt — plano para ser o melhor app do nicho

Data: 2026-12-05. Base: o port nativo (Qt 6 Quick + C++) que já está em `projetoartefinal`.

## Estado (atualizado em 2026-12-05)

**Feito e testado (`bin/test`):**
- Fase 1 inteira: olhos por contexto (Tela / Papel vegetal / Prévia / Exportação), solo, foco, vistas, grupos, visibilidade por quadro.
- Fase 2: referências, janela de preview flutuante, ajustes da caneta (botões + curva), girar/espelhar a vista, arrastar quadros.
- Fase 3: **seleção flutuante** (mover, escalar, girar, espelhar, apagar; tecla S) e **balde em todos os quadros**.
- Fase 5: exportação (sheet+JSON Aseprite, Godot `.tres`, sequência PNG, GIF, APNG, WebP, MP4, WebM), **caixas por quadro** (ataque, dano, encaixe, evento) no JSON, linha de comando `check`/`export`/`skill install`.
- Seletor de arquivos pelo xdg-desktop-portal (referências e pasta de exportação).

**Ainda não feito:** mapas e tilesets, ferramentas de rig (warp, laço, ossos, pose, intercalação), biblioteca, laço/varinha mágica, motor de pincel com textura, linha limpa visual, paletas e recolorir, canvas GPU (QRhi), toda a Fase 4 (x-sheet, áudio, região de reprodução, cels vinculados, espaçamento, câmera), direções, troca de paleta, link com o Godot, medir latência com a Wacom real, recuperação de travamento, projetos grandes, atalhos personalizáveis / paleta de comandos / tour, tradução em inglês, pacote (PKGBUILD/Flatpak).


## Onde competir

"Melhor app do mercado" no geral significa bater Clip Studio Paint, Toon Boom Harmony e Krita. Cada um tem mais de 10 anos de desenvolvimento. O ButureArt ganha se for **o melhor app para animar personagens 2D quadro a quadro para jogos**, com uma mesa digitalizadora, no Linux. Hoje ninguém ocupa bem esse espaço:

| App | Ponto forte | Onde falha para esse uso |
|---|---|---|
| Krita | pincéis, pressão | animação limitada, nada de pipeline de jogo |
| OpenToonz | animação tradicional | interface difícil, exportação para jogo fraca |
| Aseprite | sprites e exportação para jogo | só pixel art, sem pressão de verdade |
| Clip Studio | desenho e animação | não roda no Linux, assinatura paga |
| Toon Boom | estúdio profissional | caro, pesado, voltado para TV |

O diferencial do ButureArt: **traço com pressão bom como o do Krita, animação simples como a do Procreate Dreams, e a exportação para jogo do Aseprite**, tudo num app só, com projetos em pastas abertas (PNG + JSON) que o Godot lê direto.

As prioridades seguem essa ordem: o que bloqueia o uso no dia a dia → o pedido de camadas → o que diferencia → acabamento.

---

## Fase 1 — Escolher quais camadas aparecem *(pedido atual)*

### Como está hoje
- Cada camada tem um **olho** (`visible`). Ele vale para tudo ao mesmo tempo: tela, papel vegetal, reprodução e miniaturas. A configuração é uma só por animação.
- Cada camada também tem **"entra no PNG final"** (`inFinal`), que só afeta o PNG exportado.
- Esconder o Rascunho para ver a animação limpa e depois voltar a mostrar para desenhar são 2 cliques, toda vez. Não dá para manter o rascunho visível ao desenhar e escondido ao reproduzir.

### O que fazer

**1.1 Solo e atalhos de visibilidade** (P)
- Alt+clique no olho mostra **só aquela camada** (solo). Alt+clique de novo devolve a visibilidade de antes.
- Arrastar o cursor por cima dos olhos liga ou desliga várias camadas de uma vez, como no Photoshop e no Krita.
- Clique direito no olho abre um menu: "Mostrar todas", "Esconder as outras", "Inverter".
- Atalhos: Ctrl+Alt+1…9 alterna a camada N.

**1.2 Visibilidade por contexto** (M), o ponto principal
- Em vez de um só olho, cada camada ganha 4 chaves: **Tela · Papel vegetal · Reprodução · Exportação**. A Exportação substitui o `inFinal` atual.
- No painel de camadas, o olho continua sendo o controle rápido (Tela). As outras 3 chaves aparecem como ícones pequenos ao lado, ou numa linha que expande.
- Os padrões resolvem o caso mais comum sem configurar nada:
  - **Rascunho:** Tela ✓ · Papel vegetal ✗ · Reprodução ✗ · Exportação ✗
  - **Demais camadas:** tudo ✓
- As miniaturas da linha do tempo seguem a Exportação, ou seja, mostram o quadro como ele vai sair.
- O botão de reproduzir usa o contexto Reprodução. Fica fácil desenhar com o rascunho e conferir a animação limpa.

**1.3 Vistas (conjuntos salvos)** (M)
- Uma vista é uma combinação de visibilidade e opacidade de exibição com nome, por exemplo "Só linha", "Linha + cor", "Tudo" ou "Sem sombra".
- As vistas ficam num seletor no topo do painel de camadas. As teclas F1 a F4 trocam de vista.
- Ficam salvas em `animacao.json` (`views: [{name, layers: {id: {show, viewOpacity}}}]`). Um botão "Aplicar a todas as animações do personagem" copia a vista para as outras.

**1.4 Opacidade de exibição** (P)
- Um controle separado da opacidade real. Ele muda só como a camada aparece na tela. Exemplo: ver o rascunho a 25% sem mudar o PNG.
- Opção **"Destacar camada atual"**: as outras camadas ficam a 30% e dessaturadas enquanto você desenha. Atalho: Ctrl+Shift+H.

**1.5 Grupos de camadas** (G)
- Pastas com olho, bloqueio e opacidade próprios. O conteúdo herda a visibilidade da pasta. Exemplo: um grupo "Cabelo" com linha, cor e sombra do cabelo.
- O recorte (`clip`) passa a valer dentro do grupo.
- Esse item mexe no formato (`layers` vira uma árvore). Exige migração e precisa continuar abrindo no app antigo (achatar ao salvar ou guardar `group` como campo extra).

**1.6 Mostrar ou esconder em quadros específicos** (M)
- "Esconder neste quadro" ou "Mostrar só nestes quadros", para acessórios, efeitos e mãos trocadas.
- É guardado por cel (`hidden: true` no quadro). Na linha do tempo aparece como uma faixa por camada, que pode ficar recolhida.

**Compatibilidade.** O app antigo lê `visible` e `inFinal` e ignora campos desconhecidos. Por isso salvamos:
- `visible` = chave Tela
- `inFinal` = chave Exportação
- campos novos: `showOnion`, `showPlayback`, `viewOpacity`, `group`, `views`

Projetos antigos abrem com os padrões do item 1.2. Teste: abrir, salvar e reabrir no formato antigo sem perder nada (o teste `opensTheOldAppsProject` já faz o primeiro passo).

**Testes da fase:** `composeFrame` com cada contexto, solo e restauração, vista aplicada e salva, miniatura igual à exportação, e um teste de janela clicando os olhos com Alt.

---

## Fase 2 — Paridade com o app antigo (o que falta do port)

Sem isso o app novo não substitui o antigo.

| Item | Tamanho |
|---|---|
| Mapas e tilesets (navegador, editor de mapa, pintar tiles) | G |
| Ferramentas de rig: deformar (warp), laço + mover/escalar/girar, ossos, pose, intercalação | G |
| Referências (imagens soltas ao lado e sobre o canvas, com opacidade) | M |
| Biblioteca (Ctrl+Shift+L) | M |
| Janela de preview flutuante (reproduz em loop enquanto você desenha) | M |
| Ajustes da caneta: remapear botões, editor de curva de pressão | M |
| Girar a tela com R+arrastar, espelhar a vista (M) | P |
| Arrastar quadros para reordenar na linha do tempo | P |

---

## Fase 3 — Desenho de nível profissional

- **Seleção e transformação**: laço, retângulo, varinha mágica; mover, escalar, girar e deformar livremente; aplicar em vários quadros de uma vez. Hoje é a maior falta para corrigir desenho. (G)
- **Motor de pincel**: pincéis com textura e granulação (lápis de grafite, giz), mistura de cor (pincel molhado), dispersão, editor de pincel, importar e exportar pincéis. (G)
- **Linha limpa**: "Lazy brush" com corda visível, que é o estabilizador com zona morta já portado mais um indicador visual. Também correção de traço para fechar pontas, e afinar as pontas automaticamente. (M)
- **Cor**: sliders HSV/RGB, histórico de cores, paletas por personagem (salvas no projeto), trocar uma cor em todos os quadros (recolorir). (M)
- **Balde inteligente**: "pintar sob a linha" em todos os quadros de uma vez, com referência à camada de linha. É o que faz um app de animação de verdade: colorir 40 quadros em 1 minuto. (M)
- **Canvas GPU** (QRhi): zoom e rotação suaves em 4K, pincéis enormes sem travar. (G)

## Fase 4 — Animação

- **X-sheet / folha de tempo**, para quem anima com timing de 2s e 3s. (M)
- **Faixa de áudio com forma de onda** para sincronia labial, e scrubbing com som. (M)
- **Região de reprodução** (in e out), reprodução em velocidade reduzida e quadro a quadro com som. (P)
- **Papel vegetal configurável**: cores, opacidade por distância e modo "só linhas". (P)
- **Cels reutilizáveis**: o mesmo desenho em vários quadros, com vínculo. Editar um muda todos. (M)
- **Gráfico de espaçamento** (timing chart) e auxílio para intercalação. (M)
- **Câmera** com pan, zoom e tremor para cenas, mais vários personagens por cena. (G)

## Fase 5 — Pipeline de jogo (o diferencial)

- **Exportar**: spritesheet (PNG + JSON no formato do Aseprite), `SpriteFrames.tres` do Godot, sequência PNG, GIF, APNG, WebP e MP4/WebM (ffmpeg). (M)
- **Por quadro**: pivô (já existe), **hitbox e hurtbox**, pontos de encaixe (mão para a arma), eventos ("passo", "dano"), tudo exportado no JSON. (M)
- **Direções**: conjuntos de 4 ou 8 direções por animação, com espelhar automático (esquerda = direita espelhada). (M)
- **Troca de paleta** (skins) sem redesenhar. (M)
- **Link ao vivo com o Godot**: apontar uma pasta do projeto do jogo para o app exportar a cada salvamento, e o Godot recarrega sozinho. (P)
- **Linha de comando** `butureart export|check --json`, para CI e para agentes, sem abrir janela. (P)

## Fase 6 — Confiabilidade e desempenho

- **Latência da caneta**: medir do evento até o pixel na tela e chegar abaixo de 1 quadro a 60 Hz. Testar com a **Wacom real**, não só a virtual. (M)
- Recuperação depois de travamento (o diário de traços volta o último traço). O autosave e os backups já existem. (M)
- Projetos grandes: carregar quadros sob demanda, desfazer em tiles para economizar memória. (M)
- Avisos claros na janela: disco cheio, pasta sem permissão, caneta não detectada. (P)

## Fase 7 — Acabamento e distribuição

- `?` mostra todos os atalhos. Atalhos personalizáveis. Paleta de comandos (Ctrl+K). (P)
- Primeiro uso guiado: criar personagem, primeira animação, exportar. (P)
- Interface em inglês (o catálogo `en.json` já está pronto para traduzir). (P)
- Pacote para Arch/omarchy-pkgs e Flatpak. O Qt permite builds para Windows e macOS mais tarde, o que amplia o mercado. (M)
- Site e vídeo curto mostrando o fluxo desenhar → animar → exportar para o Godot. (P)

---

## Ordem sugerida

1. **Fase 1.1 + 1.2 + 1.4** (solo, visibilidade por contexto, opacidade de exibição): pequeno, resolve o pedido e muda o uso diário.
2. **Fase 2**, os itens P e M (rotação, arrastar quadros, ajustes da caneta, preview, referências) e depois os G (mapas, rig).
3. **Fase 3**: seleção e transformação, balde em todos os quadros.
4. **Fase 5**: exportação para o Godot com hitboxes. É o que faz alguém trocar de app.
5. **Fase 1.3, 1.5 e 1.6** (vistas, grupos, visibilidade por quadro), Fase 4 e o restante.

Tamanhos: P = até 1 dia, M = alguns dias, G = 1 semana ou mais. Cada item entra com testes no `bin/test`, uma captura conferida (`BUTUREART_SHOTS`) e, quando envolver a caneta, uma rodada do `tools/test-real.sh`.
